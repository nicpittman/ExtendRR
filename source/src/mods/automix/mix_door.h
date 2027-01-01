/* mix_door.h -- ExtendRR: AUTOMIX: a song comes in at the right speed, and nobody hears it before its beats are together. Part of
 * mix_run.c, which includes it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   pace     before every start: in time for a blend, else its own tempo. Never the one that was left there: a slider from an hour ago, or
 *            SYNC, which holds its last tempo through every song that is loaded as long as the other deck is not its MASTER
 *   door     the new song runs unheard until its beats are together with the old one's. The blend keeps its place for a quarter of its length,
 *            that part is hardly heard anyway; after that it waits, a bar at a time
 *   gently   they do not come together: no blend, but no break and no loading either. The old one goes down over four bars, the new one comes on its bar
 *   sooner   they come apart in the mix: it is finished in four bars
 */
#define WAITS 16                                 /* bars that the door stays shut at most */
#define SLOW  20000                              /* ppm: faster than that it is not heard */

static int holds(const struct mx_run *m, const struct mx_look *l)    /* the player's own SYNC keeps the new song in time */
{
    const struct mx_deck *n = &l->d[!m->cur];
    return m->plan.kind == MX_BLEND && n->sync && n->led && !m->nosync && !m->plan.half;
}
static void loosen(const struct mx_port *p, int d) { if (!p->loose(p->c, d)) p->say(p->c, "SYNC off, it held another tempo", d, 0); }
static void pace(struct mx_run *m, const struct mx_look *l, const struct mx_port *p, int32_t ppm)
{
    int c = m->cur, f = !c;
    if (l->d[c].sync && l->d[c].led) loosen(p, c);                   /* the new deck is its MASTER: the song that is heard would jump to the new one as soon as that runs */
    if (holds(m, l)) return;
    if (l->d[f].sync) loosen(p, f);
    else if (m->handed && m->plan.kind != MX_BLEND) return;          /* somebody has set TEMPO for this song */
    p->tempo(p->c, f, m->sent = ppm); m->bent |= (uint8_t)(1 << f);
}
/* Whole bars off, because the old song jumped or the start came late: taken as it is, the ones still fall together. Only what is left is pulled in */
static void in_step(struct mx_run *m, const struct mx_look *l)
{
    int64_t bar = 4 * Q, by = l->d[!m->cur].beat - mx_beat_of(&m->plan, l->d[m->cur].beat), bars = (by + (by > 0 ? bar / 2 : -bar / 2)) / bar;
    if (!bars) return;
    m->plan.at -= bars * (m->plan.half == 1 ? 2 * bar : m->plan.half == 2 ? bar / 2 : bar);
    mx_lock_new(&m->lock); m->locked = 0;
}
static void gently(struct mx_run *m, const struct mx_look *l, const struct mx_port *p, int64_t beat, int64_t us)
{
    int f = !m->cur, one = l->song[f] && l->song[f]->lines ? l->song[f]->line[0] % 4 : 0;
    int64_t bar = 4 * Q, end = (int64_t)mx_last(l->song[m->cur], 0) * Q, t = 4 * bar, new_us = beat_us(l->d[f].own_x100);
    p->say(p->c, "the beats do not come together: a fade", f, m->lock.off);
    if (beat + t + bar > end) t = end - bar - beat;
    if (t < Q) t = Q;
    m->plan.kind = MX_FADE; m->plan.why = MXW_LOCK; m->plan.brief = m->plan.half = m->plan.clock = 0; m->plan.ppm = 0; m->handed = 0;
    pace(m, l, p, 0);
    if (new_us) {                                /* its next bar after that */
        int64_t at = l->d[f].beat + t * us / new_us - one * Q; at = (at + bar - 1) / bar * bar + one * Q;
        t = (at - l->d[f].beat) * new_us / us;
        if (beat + t + Q > end && t > bar * new_us / us + Q) t -= bar * new_us / us;
    }
    m->plan.from = beat; m->plan.swap = beat + t; m->plan.to = m->plan.swap + bar; m->plan.bars = (uint8_t)((t + 2 * Q) / bar);
    m->v0[0] = m->b0[0] = m->b0[1] = 1; m->v0[1] = 0; m->swapped = m->due = 0; m->mid[0] = m->mid[1] = m->high[0] = m->high[1] = 1;
    p->fade(p->c, f, 0, 1, 20); p->tone(p->c, f, 1, 1, 20);
    grip(m, l); turn(m, l, MXS_MIX); m->tuned = l->now;
}
static int door(struct mx_run *m, const struct mx_look *l, const struct mx_port *p, int64_t beat, int64_t us)        /* the place is there. 1 = it may be heard now */
{
    int64_t bar = 4 * Q, end; int f = !m->cur, moved = 0, far = m->lock.off < 0 ? -m->lock.off : m->lock.off;
    if (m->mine & (MXM_BEATS << f)) return 1;                        /* the beats are the hand's */
    if (m->lock.sure && far < MX_LOST_US && m->lock.tune <= SLOW && m->lock.tune >= -SLOW) return 1;       /* not while it is still pulled in fast: that would be heard */
    if (beat < m->plan.from + (m->plan.to - m->plan.from) / 4) return 0;
    if (!m->waited++) p->say(p->c, "the beats are not together yet: it waits", f, m->lock.off);
    if (m->waited == 3 || m->waited == 9) { m->nosync = 1; pace(m, l, p, m->ppm + m->lock.tune); }       /* the player's SYNC did not do it, or the tempo did not get there */
    end = (int64_t)mx_last(l->song[m->cur], 0) * Q;
    while (m->waited <= WAITS && m->plan.from <= beat && l->d[f].left_ms > (m->plan.to - beat) * us / Q / 1000 + 10000) {
        if (m->plan.to + bar <= end) { m->plan.swap += bar; m->plan.to += bar; }
        else if (m->plan.to - m->plan.from <= 3 * bar) break;        /* the song is nearly over: it begins some beats later, and three bars are left at least */
        m->plan.from += m->plan.to - m->plan.from >= 5 * bar ? bar : Q; moved = 1;
        if (m->plan.swap < m->plan.from + bar) m->plan.swap = m->plan.from + bar;
    }
    m->plan.bars = (uint8_t)((m->plan.to - m->plan.from) / bar);
    if (!moved || m->plan.from <= beat) gently(m, l, p, beat, us);
    return 0;
}
static void sooner(struct mx_run *m, const struct mx_port *p, int64_t beat)
{
    int64_t bar = 4 * Q, next = m->plan.from + ((beat - m->plan.from) / bar + 1) * bar;
    m->hurry = 1;
    if (m->plan.to <= next + 3 * bar) return;
    p->say(p->c, "the beats came apart: finished in four bars", !m->cur, m->lock.off);
    for (int i = 0; i < 2; i++) { m->v0[i] = m->v[i]; m->b0[i] = m->b[i]; }
    m->plan.from = beat; m->plan.to = next + 3 * bar; if (!m->swapped) m->plan.swap = next;
}
