/* dt_plan.c -- ExtendRR, deck test: the parts of a run and what comes of them. See dt_plan.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "dt_plan.h"

const char *const DT_CASE_NAME[DT_CASES + 1] = { "CDJ VIEW, STOCK DRAWS", "CDJ VIEW, STOCK RESTS", "VJ VIEW, HEAVIEST", "BEAT FX AND COLOR FX", "SONG LIST AND LOAD", "LONG" };

const char *const DT_CASE_SAY[DT_CASES + 1] = { "CDJ View", "CDJ View, stock screen paused", "VJ View, heaviest picture", "BEAT FX and COLOR FX", "Song list and a new song", "20 minutes" };

int dt_part_ms(const struct dt_part *p)
{
    static const int32_t MS[] = { 18000, 18000, 18000, 15000, 40000, 1200000 };          /* LIST: about so long, it ends when all is done */
    return p->decks == 2 && p->what <= DT_REST ? 15000 : MS[p->what];
}
static void add(struct dt_plan *q, int decks, int what)
{
    if (q->n >= DT_PARTS) return;
    struct dt_part *p = &q->p[q->n++];
    memset(p, 0, sizeof *p);
    p->decks = (uint8_t)decks; p->what = (uint8_t)what; dt_none(p->v);
}
void dt_quick(struct dt_plan *q, int guided, int rest)
{
    memset(q, 0, sizeof *q);
    add(q, 2, DT_DRAW); if (rest) add(q, 2, DT_REST);
    for (int n = 3; n <= 4; n++) for (int c = 0; c < DT_CASES; c++) if ((guided || !dt_guided(c)) && (rest || c != DT_REST)) add(q, n, c);
}
void dt_long(struct dt_plan *q, int decks) { memset(q, 0, sizeof *q); add(q, decks, DT_LONG); }

const struct dt_part *dt_find(const struct dt_plan *q, int decks, int what)
{
    for (int i = 0; i < q->n; i++) if (q->p[i].decks == decks && q->p[i].what == what && q->p[i].done) return &q->p[i];
    return NULL;
}
static void judge(struct dt_plan *q, struct dt_part *p)
{
    if (p->why[0]) { p->a = (struct dt_answer){ DT_OPEN, DT_RULES, 0 }; return; }
    const struct dt_part *alone = p->decks > 2 ? dt_find(q, 2, p->what) : NULL;
    p->a = dt_judge(p->v, alone && !alone->why[0] ? alone->v : NULL);
}
static int planned(const struct dt_plan *q, int decks, int what) { for (int i = 0; i < q->n; i++) if (q->p[i].decks == decks && q->p[i].what == what) return 1; return 0; }
int dt_next(struct dt_plan *q, const int32_t *v, const char *why)
{
    if (q->at >= q->n) return 0;
    struct dt_part *p = &q->p[q->at++];
    if (v) memcpy(p->v, v, sizeof p->v);
    snprintf(p->why, sizeof p->why, "%s", why ? why : "");
    p->done = 1;
    if (q->at == q->n && p->what != DT_LONG) for (int c = 0; c < DT_CASES; c++) {             /* all have run: which of them have to be run with two decks alone? */
        int want = 0;
        for (int i = 0; i < q->n; i++) want |= q->p[i].decks > 2 && q->p[i].what == c && q->p[i].done && !q->p[i].why[0] && dt_wants_alone(q->p[i].v);
        if (want && !planned(q, 2, c)) add(q, 2, c);
    }
    for (int i = 0; i < q->n; i++) if (q->p[i].done) judge(q, &q->p[i]);
    return q->at < q->n;
}
int32_t dt_left_ms(const struct dt_plan *q, int32_t in_part)
{
    int32_t ms = 0;
    for (int i = q->at; i < q->n; i++) ms += dt_part_ms(&q->p[i]) + DT_SETTLE_MS + (q->p[i].decks > 2 ? DT_LOADS_MS : 0);
    return ms > in_part ? ms - in_part : 0;
}
int dt_result(const struct dt_plan *q, int decks, const struct dt_part **by)
{
    struct dt_answer a[DT_PARTS]; const struct dt_part *p[DT_PARTS]; int n = 0, which;
    for (int i = 0; i < q->n; i++) if (q->p[i].decks == decks) { p[n] = &q->p[i]; a[n] = q->p[i].a; if (!q->p[i].done) a[n].word = DT_OPEN; n++; }
    int w = dt_total(a, n, &which);
    if (by) *by = which >= 0 ? p[which] : NULL;
    return w;
}
void dt_why(char *o, unsigned cap, const struct dt_part *p)
{
    if (!p->done) snprintf(o, cap, "not tested");
    else if (p->why[0]) snprintf(o, cap, "%s", p->why);
    else if (p->a.rule >= DT_RULES) snprintf(o, cap, "all limits kept");
    else if (p->a.word == DT_OPEN && !p->a.base) snprintf(o, cap, "not measured: %s", DT_LIMIT[p->a.rule].name);
    else snprintf(o, cap, "%s%s", p->a.rule == DT_R_GAP && p->a.word == DT_JUST ? "close to a gap in the sound" : DT_LIMIT[p->a.rule].bad, p->a.base ? ", with 2 decks too" : "");
}
