/* pf_rank.c -- ExtendRR: "Find savings", the numbers behind the answer (see pf_rank.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "pf_rank.h"

#define LEAST_SPREAD 2                           /* 0.2 points: the player counts hundredths of a second, so less cannot be told */

static int32_t more(int32_t a, int32_t b) { return a > b ? a : b; }
static int32_t apart(int32_t a, int32_t b) { return a > b ? a - b : b - a; }

static void longest(struct xrr_prof_near *o, const struct xrr_prof_long *b)
{
    int at = o->n;
    if (at >= XRR_PROF_LONG) { if (b->us <= o->top[--at].us) return; } else o->n++;
    for (; at > 0 && o->top[at - 1].us < b->us; at--) o->top[at] = o->top[at - 1];
    o->top[at] = *b;
}
void pf_and(struct pf_pass *o, const struct pf_pass *m)
{
    if (m->mhz) o->mhz = o->mhz ? (int32_t)(((int64_t)o->mhz * o->ms + (int64_t)m->mhz * m->ms) / (o->ms + m->ms > 0 ? o->ms + m->ms : 1)) : m->mhz;
    if (m->mb > 0 && (o->mb <= 0 || m->mb < o->mb)) o->mb = m->mb;
    o->ms += m->ms; o->done += m->done;
    for (int c = 0; c < 2; c++) {
        o->of[c] += m->of[c]; o->idle[c] += m->idle[c];
        o->busy[c] = o->of[c] && o->idle[c] <= o->of[c] ? (int32_t)((uint64_t)(o->of[c] - o->idle[c]) * 1000 / o->of[c]) : 0;
    }
    struct xrr_prof_near *a = &o->s; const struct xrr_prof_near *b = &m->s;
    a->blocks += b->blocks; a->us += b->us; a->close += b->close; a->late += b->late; a->gaps += b->gaps; a->clocks += b->clocks;
    if (b->gap_us > a->gap_us) a->gap_us = b->gap_us;
    if (b->waited_us > a->waited_us) a->waited_us = b->waited_us;
    for (int i = 0; i < XRR_PROF_NEAR; i++) a->step[i] += b->step[i];
    for (int i = 0; i < PT_N; i++) a->part[i] += b->part[i];
    for (int i = 0; i < b->n && i < XRR_PROF_LONG; i++) longest(a, &b->top[i]);
}
int pf_most(const uint32_t *step, uint32_t blocks, int of1000)
{
    uint64_t need = ((uint64_t)blocks * (unsigned)of1000 + 999) / 1000, n = 0;
    if (!blocks) return 0;
    for (int i = 0; i < XRR_PROF_NEAR; i++) if ((n += step[i]) >= need) return 25 * (i + 1);
    return 25 * XRR_PROF_NEAR;
}
void pf_snd_of(struct pf_snd *o, const struct pf_pass *p)
{
    const struct xrr_prof_near *s = &p->s;
    memset(o, 0, sizeof *o);
    if (!s->blocks) return;
    *o = (struct pf_snd){ 1, (int32_t)(s->us / s->blocks), pf_most(s->step, s->blocks, 999), s->n ? (int32_t)s->top[0].us : 0, (int32_t)s->close, (int32_t)(s->late + s->gaps), (int32_t)s->gap_us };
}
void pf_snd_and(struct pf_snd *o, const struct pf_snd *m)
{
    if (!m->known) return;
    if (!o->known) { *o = *m; return; }
    *o = (struct pf_snd){ 1, more(o->mean, m->mean), more(o->most999, m->most999), more(o->longest, m->longest), o->close + m->close, o->late + m->late, more(o->gap, m->gap) };
}
int pf_as_good(const struct pf_snd *with, const struct pf_snd *alone)
{
    if (!with->known || !alone->known) return -1;
    return with->late <= alone->late && (with->longest <= XRR_PROF_CLOSE || with->longest <= alone->longest);
}

void pf_gain(struct pf_saved *o, const struct pf_pass q[4])
{
    struct pf_snd s[4], on, off;
    o->how = PF_MEASURED;
    for (int c = 0; c < 2; c++) {
        o->gain[c] = (q[1].busy[c] + q[2].busy[c] - q[0].busy[c] - q[3].busy[c]) / 2;
        o->spread[c] = more(LEAST_SPREAD, more(apart(q[0].busy[c], q[3].busy[c]), apart(q[1].busy[c], q[2].busy[c])));
        o->proven[c] = o->gain[c] > o->spread[c];
    }
    for (int i = 0; i < 4; i++) pf_snd_of(&s[i], &q[i]);
    on = s[0]; pf_snd_and(&on, &s[3]); off = s[1]; pf_snd_and(&off, &s[2]);
    o->sound = (int8_t)pf_as_good(&on, &off);
    o->us = s[0].known && s[1].known && s[2].known && s[3].known ? (s[1].mean + s[2].mean - s[0].mean - s[3].mean) / 2 : 0;
}
void pf_gain_one(struct pf_saved *o, const struct pf_pass q[2])
{
    struct pf_snd on, off;
    o->how = PF_MEASURED; o->one = 1;
    for (int c = 0; c < 2; c++) { o->gain[c] = q[1].busy[c] - q[0].busy[c]; o->spread[c] = 0; o->proven[c] = 0; }
    pf_snd_of(&on, &q[0]); pf_snd_of(&off, &q[1]);
    o->sound = (int8_t)pf_as_good(&on, &off); o->us = on.known && off.known ? off.mean - on.mean : 0;
}
static int32_t worth(const struct pf_saved *r)   /* only what is proven counts */
{
    if (!r->how) return -2;
    if (r->one) return 0;
    if (!r->proven[0] && !r->proven[1]) return -1;
    return (r->proven[0] ? r->gain[0] : 0) + (r->proven[1] ? r->gain[1] : 0);
}
void pf_rank(struct pf_saved *r, int n)
{
    for (int i = 1; i < n; i++) for (int k = i; k > 0 && worth(&r[k]) > worth(&r[k - 1]); k--) { struct pf_saved t = r[k]; r[k] = r[k - 1]; r[k - 1] = t; }
}
#define T10(x) (int)((x) / 10), (int)((x) % 10)
void pf_saved_line(const struct pf_saved *r, char *o, size_t n)
{
    static const char *const SOUND[] = { "sound not counted", "SOUND WORSE", "sound as good" };
    const char *snd = r->how == PF_COUNTED ? "counted, not tried" : SOUND[r->sound + 1];
    int c = r->proven[0] ? 0 : 1, best = r->gain[1] > r->gain[0];
    if (!r->how) snprintf(o, n, "%s: not measured. %s", r->name, r->why);
    else if (r->one) snprintf(o, n, "%s: %d.%d points, processor %d, one pair, %s", r->name, T10(r->gain[best] > 0 ? r->gain[best] : 0), best + 1, snd);
    else if (r->proven[0] && r->proven[1]) snprintf(o, n, "%s: %d.%d + %d.%d points, processors 1 + 2, %s", r->name, T10(r->gain[0]), T10(r->gain[1]), snd);
    else if (r->proven[c]) snprintf(o, n, "%s: %s%d.%d points, processor %d, %s", r->name, r->how == PF_COUNTED ? "up to " : "", T10(r->gain[c]), c + 1, snd);
    else snprintf(o, n, "%s: not proven. %d.%d points, chance makes %d.%d", r->name, T10(r->gain[best] > 0 ? r->gain[best] : 0), T10(r->spread[best]));
}
int pf_holds(const struct pf_step *s, int n)
{
    int last = -1;
    for (int i = 0; i < n; i++) {
        if (!s[i].is) continue;
        if (s[i].is != 1 || s[i].snd.late || s[i].snd.close || (s[i].p.mb > 0 && s[i].p.mb < PF_LEAST_MB)) break;
        last = i;
    }
    return last;
}
