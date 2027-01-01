/* mix_core.c -- ExtendRR: AUTOMIX, the sums. See mix_core.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
#include <string.h>
#include "mix_core.h"

#define BAR     4                        /* beats */
#define PHRASE  64                       /* 16 bars: what is counted without phrases, and inside a long one */
#define Q       65536
#define TAIL_MS 300                      /* the last beat that counts is that far before the end of the file */
#define SOON_MS 2000                     /* the shortest way into a mix: mix_run.c sets the tempo 1.5 s before the start */

/* ---------------------------------- a song ----------------------------------- */
int32_t mx_ms(struct mx_song *s, uint32_t beat)
{
    struct bm_beat a, b;
    if (s->beats < 2) return -1;
    if (beat < s->beats) return s->g.read(s->g.ctx, beat, &a) ? -1 : (int32_t)a.ms + s->g.offset_ms;
    if (beat > s->beats + BAR || s->g.read(s->g.ctx, s->beats - 2, &a) || s->g.read(s->g.ctx, s->beats - 1, &b) || b.ms <= a.ms) return -1;
    return (int32_t)(b.ms + (beat - s->beats + 1) * (b.ms - a.ms)) + s->g.offset_ms;
}
static void line(struct mx_song *s, uint32_t beat, int kind)
{
    int32_t ms;
    if (s->lines == MX_LINES || beat > 65535 || (s->lines && beat <= s->line[s->lines - 1])) return;
    if ((ms = mx_ms(s, beat)) < 0 || (s->len_ms > 0 && ms > s->len_ms - TAIL_MS)) return;
    s->line[s->lines] = (uint16_t)beat; s->kind[s->lines++] = (uint8_t)kind;
}
static void part(struct mx_song *s, uint32_t a, uint32_t z, int kind)            /* from a to z, with a line every 16 bars */
{
    line(s, a, kind);
    for (uint32_t b = a + PHRASE; b + 2 * BAR * BAR <= z; b += PHRASE) line(s, b, kind);
}
void mx_lines(struct mx_song *s, const struct xrr_phrase *p, int n)
{
    struct bm_beat b; uint32_t one = 0;
    s->lines = 0; s->known = 0;
    if (s->beats < 2 * BAR) { s->beats = 0; return; }
    if (n > 0) {
        for (int i = 0; i < n; i++) {
            uint32_t z = i + 1 < n ? p[i + 1].beat : s->beats;
            if (p[i].beat >= s->beats || z <= p[i].beat) break;
            part(s, p[i].beat, z, p[i].kind);
        }
        line(s, s->beats, PHR_NONE);
        if (s->lines > 1) { s->known = 1; return; }
        s->lines = 0;
    }
    while (one < BAR && (s->g.read(s->g.ctx, one, &b) || b.bar != 1)) one++;
    if (one == BAR) one = 0;                     /* a grid without bars: its first beat */
    for (uint32_t i = one; i <= s->beats && s->lines < MX_LINES; i += PHRASE) line(s, i, PHR_NONE);
}

/* ----------------------------------- a mix ------------------------------------ */
static int outro(const struct mx_song *s)        /* the first line of the outro at the end, -1 = there is none */
{
    int i = s->lines - 1;
    if (!s->known || i < 1 || s->kind[i - 1] != PHR_OUTRO) return -1;
    for (i--; i > 0 && s->kind[i - 1] == PHR_OUTRO; i--) ;
    return i;
}
static int soft_part(const struct mx_song *s, int i) { return s->kind[i] == PHR_OUTRO || s->kind[i] == PHR_DOWN; }
static int in_time(const struct mx_song *s, int i, int64_t first) { return (int64_t)s->line[i] * Q >= first; }
/* a long blend, least .. most beats, not before first. With phrases: from a line in the quiet end, the outro first, and as many times eight bars as there
 * are; 0 = no quiet end has that room. Counted lines: a pair of them, as late as there is one */
static int two_lines(const struct mx_song *s, int64_t first, int least, int most, int *from, int *to)
{
    int last = s->lines - 1, o = outro(s), a = last;
    if (s->known) {
        while (a > 0 && soft_part(s, a - 1)) a--;
        for (int back = 0; back < 2; back++)                         /* the outro and what comes in it; then the quiet part before it, from its end */
            for (int i = back ? (o < 0 ? last : o) - 1 : o < 0 ? last : o; back ? i >= a : i < last; i += back ? -1 : 1) {
                int d = s->line[last] - s->line[i]; d = d > most ? most : d; d -= d % (8 * BAR);
                if (d >= least && in_time(s, i, first)) { *from = s->line[i]; *to = *from + d; return 1; }
            }
        return 0;
    }
    for (int e = s->lines - 1; e > 0; e--)
        for (int a = 0; a < e; a++) { int d = s->line[e] - s->line[a]; if (d <= most && d >= least && in_time(s, a, first)) { *from = s->line[a]; *to = s->line[e]; return 1; } }
    return 0;
}
/* eight bars up to a line: the first one inside the outro, else the last one there is */
static int one_line(const struct mx_song *s, int64_t first, int before, int *at)
{
    int o = outro(s);
    if (o >= 0) for (int e = before ? o + 1 : o; e < s->lines; e++) if ((int64_t)(s->line[e] - before) * Q >= first && s->line[e] >= before) { *at = s->line[e]; return 1; }
    for (int e = s->lines - 1; e > 0; e--) {
        if (!before && !s->known && e == s->lines - 1 && s->beats < s->line[e] + 4u * BAR) continue;       /* counted lines: not in the last bars, where a song may be silent already */
        if (s->line[e] >= before && (int64_t)(s->line[e] - before) * Q >= first) { *at = s->line[e]; return 1; }
    }
    return 0;
}
int32_t mx_last(struct mx_song *s, int more)
{
    int32_t end = (int32_t)s->beats + more, ms;
    while (end > 0 && s->len_ms > 0 && ((ms = mx_ms(s, (uint32_t)end)) < 0 || ms > s->len_ms - TAIL_MS)) end--;
    return end;
}
/* for a change from one to the other that comes soon: the next line, or the next four bars counted from the last one, two with MIX NOW. 0 = the song is over by then */
static int next_place(struct mx_song *s, int64_t first, int bars, int *at)
{
    int i = 0, x;
    while (i < s->lines && (int64_t)s->line[i] * Q < first) i++;
    x = i ? s->line[i - 1] : s->line[0] % BAR;
    while ((int64_t)x * Q < first) x += bars * BAR;
    if (i < s->lines && s->line[i] < x) x = s->line[i];
    *at = x;
    return x < mx_last(s, 0);
}
/* no line is left, or it is wanted now: from the next bar on, eight bars, four at least; most 0: the next bar, at the very end
 * the next beat, for a change from one to the other. 0 = the song is over by then */
static int at_once(struct mx_song *s, int64_t first, int most, int *from, int *to)
{
    int32_t end = mx_last(s, most ? 0 : BAR); int one = s->line[0] % BAR, at = (int)((first + Q - 1) / Q), bar = at + (one - at % BAR + BAR) % BAR;
    for (int n = most > 8 * BAR ? 8 * BAR : most; n >= 4 * BAR; n -= BAR) if (bar + n <= end) { *from = bar; *to = bar + n; return 1; }
    if (most) return 0;
    *from = *to = bar < end ? bar : at;
    return *to < end;
}
/* the beat of the new song that falls on the first beat of the mix: its next phrase, if that is near, else its next bar */
static int entry(struct mx_song *s, int32_t pos_ms, int near, uint32_t *beat, int32_t *ms)
{
    int32_t at; uint32_t one;
    if (!s->beats) return 0;
    for (int i = 0; i < s->lines - 1; i++) {
        if ((at = mx_ms(s, s->line[i])) < 0 || at < pos_ms - 60) continue;
        if ((int64_t)(at - pos_ms) * s->bpm_x100 / 6000000 >= near) break;
        *beat = s->line[i]; *ms = at; return 1;
    }
    one = s->lines ? s->line[0] % BAR : 0;
    for (uint32_t lo = 0, hi = (s->beats - 1 - one) / BAR; ; ) {                     /* the first bar at or after it */
        uint32_t m = (lo + hi) / 2;
        if ((at = mx_ms(s, one + m * BAR)) < 0) return 0;
        if (lo >= hi) { *beat = one + lo * BAR; *ms = at; return at >= pos_ms - 60; }
        if (at < pos_ms - 60) lo = m + 1; else hi = m;
    }
}
static int bend(const struct mx_ask *a, struct mx_plan *p)       /* the new song's tempo in time with the old one's; 0 = no way */
{
    double own = a->nw->bpm_x100, best = 9;
    if (!own || !a->bpm_x100) { p->why = MXW_BEATS; return 0; }
    for (int h = 0; h < 3; h++) {
        double c = a->bpm_x100 * (h == 1 ? .5 : h == 2 ? 2. : 1.) / own - 1;
        if (fabs(c) + (h ? .01 : 0) < fabs(best)) { best = c; p->half = (uint8_t)h; }          /* the same tempo, if there is a choice */
    }
    p->ppm = (int32_t)(best * 1e6 + (best < 0 ? -.5 : .5)); best = fabs(best) * 1e6;
    if (a->sync && !p->half && best <= MX_MOST) return 1;            /* the player brings it there */
    if (best > MX_APART) { p->why = MXW_TEMPO; return 0; }           /* however far the slider goes: 12 % is no mix */
    if (!a->reach) { p->why = MXW_WIDE; return 0; }
    if (best > a->reach - MX_ROOM) { p->why = MXW_TEMPO; return 0; }
    return 1;
}
static int64_t earliest(const struct mx_ask *a, struct mx_plan *p, int in, int32_t ms, int lead_ms)     /* the first beat of the old song that can be reached: the new one runs up to its line first */
{
    int64_t pre = in && ms > a->pos_ms ? (int64_t)((ms - a->pos_ms) * 1000. / (1 + p->ppm * 1e-6)) : 0, us = 6000000000LL / a->bpm_x100, first;
    p->pre_us = (int32_t)pre;
    first = a->beat + ((int64_t)lead_ms * 1000 + pre) * Q / us;
    return first < a->after ? a->after : first;
}
int64_t mx_beat_of(const struct mx_plan *p, int64_t beat)
{
    int64_t by = beat - p->at;
    return (int64_t)p->line * Q + (p->half == 1 ? by / 2 : p->half == 2 ? by * 2 : by);
}
int mx_clash(int a, int b)
{
    int by;
    if (!a || !b || a == b) return 0;
    a--; b--; by = (a / 2 - b / 2 + 12) % 12;
    return by && ((a ^ b) & 1 || (by != 1 && by != 11));
}
static int old_beats(const struct mx_plan *p, int64_t n) { return (int)(p->half == 1 ? n * 2 : p->half == 2 ? n / 2 : n); }
/* how many beats of the old song the blend may have, and why not more. main: from the new song's line to where its intro is over, -1 = not known */
static int length(const struct mx_ask *a, struct mx_plan *p, int most, int *main)
{
    const struct mx_song *o = a->old, *n = a->nw; int cap = 32 * BAR, i = 0;
    *main = -1; p->early = p->brief = 0;
    if (n->known) {
        while (i < n->lines - 1 && (n->line[i] < p->line || n->kind[i] == PHR_INTRO)) i++;
        *main = old_beats(p, (int64_t)n->line[i] - p->line);
    }
    if (!o->known || !n->known) cap = 16 * BAR;                      /* nobody knows what plays there */
    if (*main >= 0 && *main < 4 * BAR) { cap = 8 * BAR; p->early = 1; p->brief = MXB_INTRO; }
    else if (*main >= 0 && *main < 16 * BAR) { cap = *main - *main % BAR; if (cap <= 8 * BAR) p->brief = MXB_START; }
    else if (o->known && (o->lines < 2 || !soft_part(o, o->lines - 2))) { cap = 8 * BAR; p->brief = MXB_OUTRO; }
    else if (*main >= 0 && *main < cap) cap = *main - *main % BAR;
    if (a->brief && cap > 8 * BAR) { cap = o->known && n->known ? 16 * BAR : 8 * BAR; if (cap == 8 * BAR) p->brief = MXB_KIND; }
    if (a->clash) { if (cap > 8 * BAR) cap = 8 * BAR; p->early = 1; p->brief = MXB_KEYS; }
    if (p->ppm > MX_FAR || p->ppm < -MX_FAR) { if (cap > 8 * BAR) cap = 8 * BAR; if (!p->brief) p->brief = MXB_TEMPO; }
    if (a->style == MX_QUICK) { if (cap > 8 * BAR) cap = 8 * BAR; if (!p->early) p->brief = MXB_NONE; }
    if (cap > most) { cap = most - most % BAR; p->brief = MXB_LATE; }
    return cap;
}
/* the intro is longer than the blend: it runs on unheard, so that the main part begins when the old song is gone. Only if there is time for that */
static void later_in(const struct mx_ask *a, struct mx_plan *p, int main, int from, int len)
{
    int32_t was = p->pre_us, ms; uint32_t by = main > len ? (uint32_t)(main - len) : 0;
    if (!by || by > 16 * BAR || p->half || by % BAR || (ms = mx_ms(a->nw, p->line + by)) < 0) return;
    if (earliest(a, p, 1, ms, SOON_MS) <= (int64_t)from * Q) p->line += by; else p->pre_us = was;
}
/* the old song has no beats: down over its last sixteen seconds, or now */
static void no_beats(const struct mx_ask *a, struct mx_plan *p)
{
    int32_t ms = 0; int64_t end = (int64_t)(a->old->len_ms - TAIL_MS) * Q / 500, first; int in;
    p->why = MXW_BEATS;
    if (a->old->beats || a->old->len_ms <= 0 || a->style == MX_CUT || a->bpm_x100 != MX_CLOCK) return;
    for (int near = a->now ? 0 : 8 * BAR; ; near = 0) {
        in = entry(a->nw, a->pos_ms, near, &p->line, &ms); if (!in) p->line = 0;
        first = earliest(a, p, in, ms, SOON_MS);                     /* the new one can be heard from here on */
        p->swap = a->now ? a->beat + 5 * BAR * Q : end - BAR * Q; if (a->now && p->swap < first) p->swap = first;
        p->from = p->swap - 8 * BAR * Q; if (p->from < a->beat + Q) p->from = a->beat + Q;
        p->to = p->swap + BAR * Q;
        if (p->swap >= first && p->to <= end && p->swap - p->from >= BAR * Q) { p->clock = 1; p->kind = MX_FADE; p->bars = (uint8_t)((p->swap - p->from + 2 * Q) / (BAR * Q)); return; }
        if (!near) return;
    }
}
void mx_plan(const struct mx_ask *a, struct mx_plan *p)
{
    int from = 0, to = 0; int32_t ms = 0;
    memset(p, 0, sizeof *p);
    p->kind = MX_END;
    if (!a->old->lines || !a->bpm_x100) { no_beats(a, p); return; }
    int in = entry(a->nw, a->pos_ms, a->now ? 0 : 8 * BAR, &p->line, &ms), fits = in && bend(a, p);
    if (!in) p->why = MXW_BEATS;
    if (!fits) { p->half = 0; p->ppm = 0; }                          /* in its own tempo then */
    int64_t first = earliest(a, p, in, ms, a->lead_ms);
    if (fits && a->style != MX_CUT && !a->plain) {
        int64_t left = old_beats(p, (int64_t)a->nw->beats - p->line) - 8 * BAR;       /* of the new song, in beats of the old: 8 bars stay for itself */
        int most = left > 32 * BAR ? 32 * BAR : (int)left, main, len = most < 4 * BAR ? 0 : length(a, p, most, &main), ok = 0;
        if (!a->now && len >= 16 * BAR && !(ok = two_lines(a->old, first, 16 * BAR, len, &from, &to))) { len = 8 * BAR; p->brief = a->old->known ? MXB_OUTRO : MXB_LATE; }
        if (!a->now && !ok && len >= 4 * BAR && (ok = one_line(a->old, first, len, &to))) from = to - len;
        if (!ok && len >= 4 * BAR && entry(a->nw, a->pos_ms, 0, &p->line, &ms)) {
            len = length(a, p, most, &main);
            for (int lead = SOON_MS; !ok && len >= 4 * BAR && lead >= SOON_MS / 2; lead -= SOON_MS / 2) ok = at_once(a->old, earliest(a, p, 1, ms, lead), len, &from, &to);
            if (ok && !a->now) { p->why = MXW_LATE; if (!p->early) p->brief = MXB_LATE; }
        }
        if (ok) {
            int half = (to - from) / 2, near = half / 3;
            p->kind = MX_BLEND; p->bars = (uint8_t)((to - from) / BAR);
            p->first_full = a->nw->first_full;
            p->from = p->at = (int64_t)from * Q; p->to = (int64_t)to * Q; p->swap = (int64_t)(from + (p->early ? 2 * BAR : half - half % BAR)) * Q;
            if (!a->now) later_in(a, p, main, from, to - from);
            for (int i = 0; i < a->old->lines && !p->early; i++) {   /* on a line, if one is near the middle: there both songs are nearly as loud as alone */
                int l = a->old->line[i], by = l > from + half ? l - from - half : from + half - l;
                if (by <= near && !((l - from) % BAR)) { near = by; p->swap = (int64_t)l * Q; }
            }
            return;
        }
        p->why = most < 4 * BAR ? MXW_SHORT : MXW_LATE;
        p->early = p->brief = 0; p->half = 0; p->ppm = 0;
    } else if (fits && a->plain) { p->why = MXW_LOCK; p->half = 0; p->ppm = 0; }
    int fade = a->style != MX_CUT && !a->echo;
    in = entry(a->nw, a->pos_ms, a->now ? 0 : 8 * BAR, &p->line, &ms); first = earliest(a, p, in, ms, a->lead_ms);
    if (a->now || !one_line(a->old, first, 0, &to)) {
        in = in && entry(a->nw, a->pos_ms, 0, &p->line, &ms);
        first = earliest(a, p, in, ms, SOON_MS / 2);
        if (!(fade && at_once(a->old, first, 8 * BAR, &from, &to)) && !next_place(a->old, first, a->now ? 2 : 4, &to) && !at_once(a->old, first, 0, &from, &to)) { if (p->why == MXW_OK) p->why = MXW_LATE; return; }
    }
    p->kind = a->style == MX_CUT ? MX_CHANGE : a->echo ? MX_ECHO : MX_FADE; p->from = p->swap = p->to = (int64_t)to * Q;
    if (!fade) return;
    p->from = p->swap - 8 * BAR * Q; if (p->from < a->beat + Q) p->from = a->beat + Q;
    if (p->from > p->swap - Q) p->from = p->swap - Q;
    p->to = p->swap + BAR * Q; p->bars = (uint8_t)((p->swap - p->from + 2 * Q) / (BAR * Q));
}

/* ---------------------------------- how loud ----------------------------------- */
/* Both songs at -1.5 dB in the middle: two different songs then add up to 1.5 dB more, and the one bass that sounds is 1.5 dB less */
#define BENT 1.454f
void mx_curve(float x, float vol[2])
{
    x = x < 0 ? 0 : x > 1 ? 1 : x;
    vol[0] = x >= 1 ? 0 : cosf(1.5707963f * powf(x, BENT));
    vol[1] = x <= 0 ? 0 : cosf(1.5707963f * powf(1 - x, BENT));
}

void mx_bass_window(const struct mx_plan *p, int64_t *start, int64_t *end)
{
    int64_t span = p->to - p->from;
    int64_t width = (span >= 16 * BAR * Q ? 8 : 4) * BAR * Q;
    if (width > span) width = span;
    int64_t at = p->swap - width / 2;
    if (at < p->from) at = p->from;
    if (at > p->to - width) at = p->to - width;
    if (p->first_full > p->line) {
        int64_t full = p->at + (int64_t)old_beats(p, p->first_full - p->line) * Q;
        if (full > at) at = full;
    }
    *start = at < p->to ? at : p->to;
    *end = *start + width < p->to ? *start + width : p->to;
}

float mx_even(float x, float swap) { return swap < .05f || swap > .95f ? x : x < swap ? x / swap / 2 : .5f + (x - swap) / (1 - swap) / 2; }
static float part_of(float x, float a, float b)  /* 0 up to a, 1 from b on, softly between them */
{
    float u = b <= a ? x >= b : (x - a) / (b - a);
    u = u < 0 ? 0 : u > 1 ? 1 : u;
    return u * u * (3 - 2 * u);
}
/* The new song begins with its highs. In the second half of the way to the swap its mids come and the old one's go, so that only one voice is in front;
 * the basses go over at the swap, and what is left of the old one loses its highs until it is gone */
void mx_tone(float x, float swap, float mid[2], float high[2])
{
    float go = part_of(x, swap / 2, swap), last = part_of(x, swap, 1);
    mid[0] = 1 - (1 - MX_BACK) * go; mid[1] = MX_BACK + (1 - MX_BACK) * go;
    high[0] = 1 - (1 - MX_BACK) * last; high[1] = 1;
}
#define FADED .4f                                /* so loud is the old song still when the new one comes: -8 dB, without its bass */
void mx_fading(const struct mx_plan *p, int64_t beat, float *vol, float *bass)
{
    float x = (float)(beat - p->from) / (float)(p->swap - p->from), y = (float)(beat - p->swap) / (float)(p->to - p->swap);
    x = x < 0 ? 0 : x > 1 ? 1 : x; y = y < 0 ? 0 : y > 1 ? 1 : y;
    *vol = (1 - (1 - FADED) * x) * (1 - y); *bass = 1 - part_of(x, .5f, 1);
}

/* ------------------------------- the beats together ------------------------------ */
#define PULL_S  4                        /* what is off is taken back over so many seconds */
#define PULL    3000                     /* ppm: 0.3 %, five cents, at most */
#define FAST    20000                    /* the same as long as it is hardly heard, and then over one second */
#define RUSH    80000                    /* and as long as nobody hears it at all */
#define EVERY   350000                   /* us between two changes */
void mx_lock_new(struct mx_lock *l) { memset(l, 0, sizeof *l); }
int mx_lock_feed(struct mx_lock *l, int64_t now, int32_t off_us)
{
    int32_t s[MX_WIN]; int k = 0;
    l->win[l->n++ % MX_WIN] = off_us;
    if (l->sure) {                               /* what the last change does is known: the readings only correct it, or their 6 ms would be followed up and down */
        l->est += (int32_t)(l->tune * (now - l->at) / 1000000); l->at = now;
        int32_t by = off_us - l->est; l->est += (by > 6000 ? 6000 : by < -6000 ? -6000 : by) / 16;
    }
    if (l->n < 5) return 0;
    for (int i = 0; i < l->n && i < MX_WIN; i++) { int j = k++; for (; j > 0 && s[j - 1] > l->win[i]; j--) s[j] = s[j - 1]; s[j] = l->win[i]; }
    int64_t sum = 0; int cut = k / 4;
    for (int i = cut; i < k - cut; i++) sum += s[i];
    l->off = (int32_t)(sum / (k - 2 * cut));                         /* the middle half of them: places are told in blocks of 6 ms */
    if (l->sure && l->off - l->est < 8000 && l->est - l->off < 8000) l->off = l->est; else { l->est = l->off; l->at = now; l->sure = 1; }
    int32_t far = l->off < 0 ? -l->off : l->off;
    if (!l->locked && far < MX_TOGETHER_US) { l->locked = 1; l->worst = 0; }
    else if (far > MX_LOST_US) l->locked = 0;
    if (l->locked && far > l->worst) l->worst = far;
    if (now - l->set_us < EVERY) return 0;
    int32_t quick = l->fast > 1 ? RUSH : FAST; if (l->room && quick > l->room) quick = l->room;
    int32_t most = l->fast ? quick : PULL, t = l->fast ? -l->off : -l->off / PULL_S; t = t > most ? most : t < -most ? -most : t;
    if (l->step) {                               /* a step is more than all of that: one for a moment, as a DJ nudges, and back */
        int64_t by = -(int64_t)l->off * 10 / 6, room = l->fast ? quick : l->step, to = l->want + (by > room ? room : by < -room ? -room : by);
        t = (int32_t)((to >= 0 ? to + l->step / 2 : to - l->step / 2) / l->step * l->step) - l->want;
    }
    if (t == l->tune) return 0;
    l->tune = t; l->set_us = now; l->n = 0;                          /* the readings from before say nothing any more */
    return 1;
}
