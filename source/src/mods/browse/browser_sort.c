/* browser_sort.c -- ExtendRR: the orders and the filters of the MODS browser's song lists.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Every order goes by one number per song. BPM, key, length, stars and the day it was added are numbers; for title,
 * artist, genre, album and label the reader makes them once, in the background, when it reads the stick (brw_ranks, 20 bytes a
 * song). So a list is put in order without looking at one letter: by counting, in one pass for each byte that
 * differs, which takes the same short time whatever the order was. No lock, no state.
 */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "browser_sort.h"

const struct brw_step brw_step[BRW_STEPS] = {
    { BY_LIST, 0 }, { BY_TITLE, 0 }, { BY_ARTIST, 0 }, { BY_BPM, 0 }, { BY_BPM, 1 }, { BY_KEY, 0 }, { BY_TIME, 0 }, { BY_TIME, 1 },
    { BY_RATING, 1 }, { BY_RATING, 0 }, { BY_GENRE, 0 }, { BY_DATE, 1 }, { BY_DATE, 0 },
    { BY_ALBUM, 0 }, { BY_LABEL, 0 }, { BY_YEAR, 1 }, { BY_YEAR, 0 }, { BY_COLOR, 0 }, { BY_PLAYS, 1 }, { BY_PLAYS, 0 },
};

/* ---------------------------------- values --------------------------------- */
/* small letters as capitals: ASCII, and the accented ones of Western Europe (two bytes, c3 xx) */
static unsigned up(const unsigned char *s, size_t i)
{
    unsigned c = s[i];
    if (c >= 'a' && c <= 'z') return c - 32;
    if (i && s[i - 1] == 0xc3 && c >= 0xa0 && c <= 0xbe && c != 0xb7) return c - 32;
    return c;
}
static int cmp_text(const char *a, const char *b)
{
    const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
    for (size_t i = 0; ; i++) {
        unsigned p = up(x, i), q = up(y, i);
        if (p != q) return p < q ? -1 : 1;
        if (!p) return 0;
    }
}
static int blank(const char *t) { return !t[strspn(t, " ")]; }
/* A text's number: its place among all of them, the same text the same number, 0 = blank. Most pairs are told apart by their
 * first eight letters, which stand in one number each: a text is only looked at when those are equal */
struct word { uint64_t head; const char *t; uint32_t ti; };
static uint64_t head_of(const char *t)
{
    const unsigned char *s = (const unsigned char *)t; uint64_t h = 0;
    for (size_t i = 0, end = 0; i < 8; i++) { unsigned c = end ? 0 : up(s, i); end = !c; h = h << 8 | c; }
    return h;
}
static int cmp_word(const void *a, const void *b)
{
    const struct word *x = a, *y = b;
    if (x->head != y->head) return x->head < y->head ? -1 : 1;
    int c = x->head & 255 ? cmp_text(x->t + 8, y->t + 8) : 0;
    return c ? c : (x->ti > y->ti) - (x->ti < y->ti);
}
static void rank_text(const struct lib *l, struct word *w, uint32_t *r, size_t field)
{
    for (uint32_t i = 0; i < l->n; i++) {
        const char *t = l->pool + *(const uint32_t *)((const char *)&l->t[i] + field);
        w[i] = (struct word){ head_of(t), t, i };
    }
    qsort(w, l->n, sizeof *w, cmp_word);
    for (uint32_t i = 0, k = 0; i < l->n; i++) {
        if (!i || w[i].head != w[i - 1].head || (w[i].head & 255 && cmp_text(w[i].t + 8, w[i - 1].t + 8))) k++;
        r[w[i].ti] = blank(w[i].t) ? 0 : k;
    }
}
#define BRW_RANKS 5
void brw_ranks(struct lib *l)
{
    uint32_t *r = realloc(l->by_title, (size_t)l->n * (1 + BRW_RANKS) * 4), k = 0;       /* behind the title order: freed with it */
    if (!r) return;
    l->by_title = r; r = l->rank = r + l->n;
    memset(r, 0, (size_t)l->n * BRW_RANKS * 4);
    const char *was = NULL, *t;
    for (uint32_t i = 0; i < l->n; i++) {        /* the reader's title order; the same title: the same number */
        t = l->pool + l->t[l->by_title[i]].title;
        if (!was || cmp_text(was, t)) k++;
        was = t; r[l->by_title[i]] = blank(t) ? 0 : k;
    }
    r += l->n; was = NULL; k = 0;
    for (uint32_t a = 0; a < l->na; a++) {
        t = l->pool + l->art[a].name;
        if (!was || cmp_text(was, t)) k++;
        was = t;
        for (uint32_t i = 0; i < l->art[a].cnt; i++) r[l->art_trk[l->art[a].first + i]] = blank(t) ? 0 : k;
    }
    struct word *w = malloc((size_t)l->n * sizeof *w + 1);
    if (!w) return;                              /* no genres, albums and labels then */
    rank_text(l, w, r + l->n, offsetof(struct trk, genre));
    rank_text(l, w, r + 2 * (size_t)l->n, offsetof(struct trk, album));
    rank_text(l, w, r + 3 * (size_t)l->n, offsetof(struct trk, label));
    free(w);
}

uint32_t brw_value(const struct lib *l, uint32_t ti, int by)
{
    const struct trk *t = &l->t[ti];
    switch (by) {
    case BY_TITLE:  return l->rank ? l->rank[ti] : 0;
    case BY_ARTIST: return l->rank ? l->rank[l->n + ti] : 0;
    case BY_GENRE:  return l->rank ? l->rank[2 * (size_t)l->n + ti] : 0;
    case BY_BPM:    return t->bpm_x100;
    case BY_KEY:    return t->keyn;
    case BY_TIME:   return t->secs;
    case BY_RATING: return t->rating <= 5 ? t->rating : 0;
    case BY_DATE:   return t->added;
    case BY_ALBUM:  return l->rank ? l->rank[3 * (size_t)l->n + ti] : 0;
    case BY_LABEL:  return l->rank ? l->rank[4 * (size_t)l->n + ti] : 0;
    case BY_YEAR:   return t->year;
    case BY_COLOR:  return t->color <= 8 ? t->color : 0;
    case BY_PLAYS:  return t->plays;
    }
    return 0;
}
unsigned brw_has(const struct lib *l, const uint32_t *t, uint32_t n)
{
    unsigned has = 1u << BY_LIST;
    for (uint32_t i = 0; i < n && has != (1u << BY_N) - 1; i++)
        for (int by = BY_TITLE; by < BY_N; by++) if (!(has >> by & 1) && brw_value(l, t[i], by)) has |= 1u << by;
    return has;
}
int brw_by_hand(const struct lib *l, const uint32_t *t, uint32_t n)
{
    for (int by = BY_TITLE; by < BY_N; by++) {
        uint32_t up = 0, down = 0, was = 0;
        for (uint32_t i = 0; i < n && by != BY_BPM; i++) {
            const uint32_t v = brw_value(l, t[i], by);
            if (v && was) { up += v > was; down += v < was; }
            if (v) was = v;
        }
        const uint32_t all = up + down;          /* fewer steps than these go one way by chance */
        if (all > (n < 12 ? 4 : 2) && (up * 16 < all || down * 16 < all)) return 0;
    }
    return 1;
}
#define BPM_NEAR 3                               /* a filter by BPM: this many on either side of the song's, rounded */
int brw_only_like(const struct lib *l, uint32_t ti, int by, struct brw_only *o)
{
    uint32_t v = by == BY_TITLE || by == BY_TIME || by == BY_PLAYS ? 0 : brw_value(l, ti, by);
    if (!v) return 0;
    o->by = (uint8_t)by; o->lo = o->hi = v;
    if (by == BY_BPM) {
        uint32_t c = v / 100 + (v % 100 >= 50);
        o->lo = c > BPM_NEAR ? (c - BPM_NEAR) * 100 : 1; o->hi = (c + BPM_NEAR) * 100;
    }
    return 1;
}

/* ---------------------------------- order ---------------------------------- */
void brw_radix(struct brw_one *a, struct brw_one *b, uint32_t n)
{
    struct brw_one *const mine = a;
    uint32_t cnt[4][256];
    if (n < 2) return;
    memset(cnt, 0, sizeof cnt);
    for (uint32_t i = 0; i < n; i++) for (int k = 0; k < 4; k++) cnt[k][a[i].v >> (8 * k) & 255]++;
    for (int k = 0; k < 4; k++) {
        uint32_t at = 0, *c = cnt[k];
        if (c[a[0].v >> (8 * k) & 255] == n) continue;           /* the same in all of them */
        for (int i = 0; i < 256; i++) { uint32_t q = c[i]; c[i] = at; at += q; }
        for (uint32_t i = 0; i < n; i++) b[c[a[i].v >> (8 * k) & 255]++] = a[i];
        struct brw_one *q = a; a = b; b = q;
    }
    if (a != mine) memcpy(mine, a, (size_t)n * sizeof *a);
}
static void by_value(const struct lib *l, struct brw_one *a, struct brw_one *b, uint32_t n, int by, int down)
{
    if (by == BY_LIST) return;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t v = brw_value(l, a[i].p.ti, by);
        a[i].v = !v ? 0xffffffffu : down ? ~v : v;               /* without one: last, both ways */
    }
    brw_radix(a, b, n);
}
static int passes(const struct lib *l, uint32_t ti, const struct brw_only *o)
{
    uint32_t v = o->by ? brw_value(l, ti, o->by) : 0;
    return !o->by || (v >= o->lo && v <= o->hi && v);
}
struct brw_pick *brw_pick(const struct lib *l, const uint32_t *t, uint32_t n, struct brw_step s, const struct brw_only *o, uint32_t *m, uint32_t *cut)
{
    const int all = o->by && o->all;
    const size_t room = (size_t)n + (all ? l->n : 0) + 1;
    struct brw_one *a = malloc(room * sizeof *a), *b = malloc(room * sizeof *b);
    uint8_t *in = all ? calloc((size_t)l->n / 8 + 1, 1) : NULL;
    struct brw_pick *r = NULL;
    uint32_t k = 0, part[3] = { 0, 0, 0 };
    if (!a || !b || (all && !in)) goto out;
    for (uint32_t i = 0; i < n; i++) {
        if (in) in[t[i] / 8] |= (uint8_t)(1u << t[i] % 8);
        if (passes(l, t[i], o)) a[k++].p = (struct brw_pick){ t[i], i };
    }
    part[1] = part[2] = k;
    if (all) {
        for (uint32_t i = 0; i < l->n; i++) {                    /* by title, as TRACK */
            uint32_t ti = l->by_title[i];
            if (!(in[ti / 8] >> ti % 8 & 1) && passes(l, ti, o)) a[k++].p = (struct brw_pick){ ti, BRW_ELSEWHERE };
        }
        part[2] = k;
    }
    for (int q = 0; q < 2; q++) {
        struct brw_one *p = a + part[q]; uint32_t c = part[q + 1] - part[q];
        if (o->by) { by_value(l, p, b, c, BY_BPM, 0); by_value(l, p, b, c, BY_KEY, 0); }
        by_value(l, p, b, c, s.by, s.down);
    }
    r = (struct brw_pick *)b;                    /* it holds more than that */
    for (uint32_t i = 0; i < k; i++) r[i] = a[i].p;
    b = NULL; *m = k; *cut = part[1];
out:
    free(a); free(b); free(in);
    return r;
}
