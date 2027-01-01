/* fx_taps.c -- ExtendRR: see fx_taps.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "fx_taps.h"

int fx_pair_has(const struct fx_pair *p, int x) { return x >= 0 && (x == p->a || x == p->b || (p->b >= 0 && x == p->stand)); }
int fx_pair_shown(const struct fx_pair *p, int i) { return !i ? p->a : p->b >= 0 && p->stand >= 0 ? p->stand : p->b; }
struct fx_join fx_pair_add(struct fx_pair *p, int x, int two)
{
    struct fx_join j = fx_join(p->a, p->b, x, two);
    int stand = j.stand >= 0 ? j.stand : j.b >= 0 && j.b == p->b ? p->stand : -1;
    if (j.gone >= 0 && j.gone == p->b) j.gone = (int8_t)fx_pair_shown(p, 1);
    *p = (struct fx_pair){ j.a, j.b, (int8_t)stand };
    return j;
}
void fx_pair_less(struct fx_pair *p, int x)
{
    if (!fx_pair_has(p, x)) return;
    int rest = p->b < 0 ? -1 : x == p->a ? fx_pair_shown(p, 1) : p->a;
    *p = FX_PAIR_NONE; p->a = (int8_t)rest;
}

void fx_taps_init(struct fx_taps *t)
{
    t->last = -1;
    for (int i = 0; i < 8; i++) t->p[i] = (struct fx_tap){ .cell = -1, .gone = { -1, -1 } };
}
static int untouched(const struct fx_tap *p, const struct fx_pair *is) { return is->a == p->left.a && is->b == p->left.b && is->stand == p->left.stand; }
static int back(struct fx_tap *p, int two, struct fx_pair *is)          /* the press that switched it off meant something else */
{
    if (p->cell < 0 || !p->off) return 0;
    p->off = 0;
    if (fx_pair_has(is, p->cell)) return 0;
    if (untouched(p, is)) *is = p->was; else fx_pair_add(is, p->cell, two ? 2 : 0);
    return 1;
}
int fx_taps_down(struct fx_taps *t, int pad, int cell, int one, int two, struct fx_pair *is, struct fx_join *j, long now)
{
    struct fx_tap *me = &t->p[pad]; int lit = fx_pair_has(is, cell), others = 0;
    for (int i = 0; i < 8; i++) if (i != pad && t->p[i].off && t->p[i].cell != cell && (!lit || (now - t->p[i].at >= FX_TAP_MS && untouched(&t->p[i], is)))) back(&t->p[i], two, is);      /* one held, this one beside it */
    const struct fx_pair was = *is;
    for (int i = 0; i < 8; i++) if (i != pad && t->p[i].cell >= 0) {
        others = 1;
        if (!lit) { t->p[i].met = 1; t->p[i].met_at = now; } else if (!t->p[i].met) t->p[i].met = 2;
    }
    *me = (struct fx_tap){ .cell = (int8_t)cell, .gone = { -1, -1 }, .lit = (uint8_t)lit, .others = (uint8_t)others, .at = now };
    t->last = pad;
    if (lit) { fx_pair_less(is, cell); me->off = 1; me->was = was; me->left = *is; return 1; }
    if (fx_pair_has(is, cell)) *j = (struct fx_join){ is->a, is->b, -1, FXJ_JOINS, is->stand };      /* it came back with the other one */
    else if (one && !others) { *is = FX_PAIR_NONE; is->a = (int8_t)cell; *j = (struct fx_join){ (int8_t)cell, -1, -1, FXJ_JOINS, -1 }; }      /* one pad: that one and nothing else, from its press on */
    else *j = fx_pair_add(is, cell, two ? 2 : 0);
    for (int i = 0, n = 0; i < 2; i++) { int x = fx_pair_shown(&was, i); if (x >= 0 && !fx_pair_has(is, x)) me->gone[n++] = (int8_t)x; }
    return 1;
}
int fx_taps_up(struct fx_taps *t, int pad, int ms, int one, int two, struct fx_pair *is, long now)
{
    struct fx_tap me = t->p[pad]; int x = me.cell, held = ms >= FX_TAP_MS;
    t->p[pad].cell = -1;
    t->p[pad].off = 0;
    if (x < 0 || me.lit || !fx_pair_has(is, x) || me.set) return 0;      /* lit: its press has done it all. Or it went by another way meanwhile */
    if (!held && one && me.met == 1 && !me.stays && me.met_at - me.at > FX_CHORD_MS && now - me.met_at < FX_CHORD_MS) {      /* the finger is on the next pad already: that one was meant */
        fx_pair_less(is, x);
        for (int i = 0; i < 8; i++) if (t->p[i].cell >= 0 && t->p[i].gone[0] < 0) t->p[i].gone[0] = (int8_t)x;
        return 1;
    }
    if (!held) {
        for (int i = 0; i < 8; i++) if (t->p[i].cell >= 0) t->p[i].stays = 1;
        return 0;
    }
    if (me.stays || (me.met == 1 && now - me.met_at < FX_TAP_MS)) return 0;        /* two together, one let go a little late */
    fx_pair_less(is, x);
    for (int i = 0; i < 2; i++) if (me.gone[i] >= 0 && !fx_pair_has(is, me.gone[i])) fx_pair_add(is, me.gone[i], two ? 2 : 0);
    return 1;
}
int fx_taps_held(const struct fx_taps *t, const struct fx_pair *is)
{
    #define THERE(q) ((q)->cell >= 0 && ((q)->off || fx_pair_has(is, (q)->cell)))
    if (t->last >= 0 && THERE(&t->p[t->last])) return t->p[t->last].cell;
    for (int i = 0; i < 8; i++) if (THERE(&t->p[i])) return t->p[i].cell;
    return -1;
}
const struct fx_pair *fx_taps_off(const struct fx_taps *t, int cell)
{
    for (int i = 0; i < 8; i++) if (t->p[i].cell >= 0 && t->p[i].cell == cell && t->p[i].off) return &t->p[i].was;
    return NULL;
}
int fx_taps_set(struct fx_taps *t, int cell, int two, struct fx_pair *is)
{
    int is_new = 0;
    for (int i = 0; i < 8; i++) if (t->p[i].cell >= 0 && t->p[i].cell == cell) { t->p[i].set = 1; is_new |= back(&t->p[i], two, is); }
    return is_new;
}
