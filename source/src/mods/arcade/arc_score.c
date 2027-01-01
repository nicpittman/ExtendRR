/* arc_score.c -- ExtendRR: RR Arcade, the best scores, and the same as a small text for the stick.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The text ends with a check number over all before it: a file that was cut off or changed counts as empty.
 */
#include "arc_small.h"
#include <string.h>
#include "arc_score.h"

static int same(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static uint32_t find(const struct arc_scores *s, const struct arc_best *b)       /* n = not there */
{
    uint32_t i = 0;
    while (i < s->n && !(s->best[i].song == b->song && s->best[i].level == b->level && s->best[i].who == b->who && s->best[i].record == b->record && same(s->best[i].game, b->game))) i++;
    return i;
}
static void take_out(struct arc_scores *s, uint32_t i) { for (s->n--; i < s->n; i++) s->best[i] = s->best[i + 1]; }
int arc_score_best(const struct arc_scores *s, const struct arc_best *of, int32_t *out)
{
    uint32_t i = find(s, of);
    if (i < s->n) *out = s->best[i].score;
    return i < s->n;
}
int arc_score_top(const struct arc_scores *s, const struct arc_best *of, int32_t *out)
{
    int there = 0;
    for (uint32_t i = 0; i < s->n; i++) {
        const struct arc_best *b = &s->best[i];
        if (b->song || b->level != of->level || b->who != of->who || !same(b->game, of->game)) continue;
        if (!there || (of->less ? b->score < *out : b->score > *out)) *out = b->score;
        there = 1;
    }
    return there;
}
int arc_score_add(struct arc_scores *s, const struct arc_best *b)
{
    struct arc_best now = *b; uint32_t i = find(s, b), songs = 0, old = ARC_BESTS; int better = 1;
    if (!b->game[0] || b->game[sizeof b->game - 1]) return 0;
    if (i < s->n) {                                            /* played again: the newest now */
        struct arc_best *w = &s->best[i]; better = b->less ? b->score < w->score : b->score > w->score;
        if (!better) now = *w;
        now.keep |= w->keep; take_out(s, i);
    }
    for (i = s->n; i-- > 0;) if (s->best[i].song) { songs++; old = i; }
    if (b->song && songs >= ARC_SONG_BESTS) take_out(s, old);
    else if (s->n >= ARC_BESTS) take_out(s, old < ARC_BESTS ? old : 0);
    s->best[s->n++] = now;
    s->unsaved |= better && now.keep;
    return better;
}

struct out { char *p; size_t n, cap; };
static void put(struct out *o, char c) { if (o->n + 1 < o->cap) o->p[o->n++] = c; }
static void puts_(struct out *o, const char *t) { while (*t) put(o, *t++); }
static void number(struct out *o, long v) { char t[12]; int n = 0; unsigned long u = v < 0 ? 0ul - (unsigned long)v : (unsigned long)v; if (v < 0) put(o, '-'); do t[n++] = (char)('0' + u % 10); while (u /= 10); while (n) put(o, t[--n]); }
static void hex(struct out *o, uint32_t v) { for (int k = 28; k >= 0; k -= 4) put(o, "0123456789abcdef"[v >> k & 15]); }
static uint32_t check(const char *t, size_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ (uint8_t)*t++) * 16777619u; return h; }
size_t arc_score_text(const struct arc_scores *s, char *out, size_t cap)
{
    struct out o = { out, 0, cap };
    puts_(&o, "RR Arcade scores 1: game, players (0 any), level (0 easy, 1 normal, 2 hard; 3 to 5 with the game's switch on), record, song (a number, no name), score\n");
    for (uint32_t i = 0; i < s->n; i++) {
        const struct arc_best *b = &s->best[i];
        if (!b->keep) continue;
        puts_(&o, b->game); put(&o, ' '); number(&o, b->who); put(&o, ' '); number(&o, b->level); put(&o, ' '); number(&o, b->record); put(&o, ' ');
        if (b->song) hex(&o, b->song); else put(&o, '-');
        put(&o, ' '); number(&o, b->score); if (b->less) puts_(&o, "ms"); put(&o, '\n');
    }
    uint32_t sum = check(out, o.n);
    puts_(&o, "end "); hex(&o, sum); put(&o, '\n');
    if (cap) out[o.n] = 0;
    return o.n;
}

struct in { const char *p, *end; };
static int word(struct in *i, char *o, size_t cap)            /* the next word of this line; its length, 0 = none or too long */
{
    size_t n = 0;
    while (i->p < i->end && *i->p == ' ') i->p++;
    for (; i->p < i->end && *i->p != ' ' && *i->p != '\n'; i->p++) { if (n + 1 >= cap || *i->p < 33 || *i->p > 126) return 0; o[n++] = *i->p; }
    o[n] = 0;
    return (int)n;
}
static int digits(const char *t, unsigned base, uint32_t max, uint32_t *v)
{
    uint64_t u = 0;
    if (!*t) return 0;
    for (; *t; t++) { unsigned d = *t >= '0' && *t <= '9' ? (unsigned)(*t - '0') : *t >= 'a' && *t <= 'f' ? (unsigned)(*t - 'a') + 10 : 99; if (d >= base || (u = u * base + d) > max) return 0; }
    *v = (uint32_t)u;
    return 1;
}
int arc_score_read(struct arc_scores *s, const char *text, size_t n)
{
    struct in i = { text, text + n }; uint8_t was = s->unsaved; uint32_t sum;
    if (!n) return 0;
    struct in e = { text + n - 9, text + n }; char last[12];
    if (n < 14 || text[n - 1] != '\n' || memcmp(text + n - 13, "end ", 4) || !word(&e, last, sizeof last) || !digits(last, 16, 0xffffffffu, &sum) || sum != check(text, n - 13)) return -1;
    while (i.p < i.end) {
        char who[4], lev[4], rec[4], song[12], score[16]; struct arc_best b; uint32_t h, l, r, g = 0, v; int k;
        memset(&b, 0, sizeof b);
        if (word(&i, b.game, sizeof b.game) && word(&i, who, sizeof who) && word(&i, lev, sizeof lev) && word(&i, rec, sizeof rec) && word(&i, song, sizeof song) && (k = word(&i, score, sizeof score)) > 0) {
            b.less = k > 2 && score[k - 2] == 'm' && score[k - 1] == 's'; if (b.less) score[k - 2] = 0;
            int minus = score[0] == '-';
            if (digits(who, 10, 2, &h) && digits(lev, 10, 5, &l) && digits(rec, 10, 99, &r) && (same(song, "-") || digits(song, 16, 0xffffffffu, &g)) && digits(score + minus, 10, 2000000000u, &v)) {
                b.who = (uint8_t)h; b.level = (uint8_t)l; b.record = (uint8_t)r; b.song = g; b.score = minus ? -(int32_t)v : (int32_t)v; b.keep = 1;
                arc_score_add(s, &b);
            }
        }
        while (i.p < i.end && *i.p != '\n') i.p++;
        if (i.p < i.end) i.p++;
    }
    s->unsaved = was;
    return 0;
}
