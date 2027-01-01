/* mix_run.c -- ExtendRR: AUTOMIX, what happens when. See mix_run.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "mix_run.h"

#define Q        65536
#define IDLE     50000
#define FINE     4000
#define ORDER_MS 60                              /* one order lasts so long, the next one comes after 40 ms */
#define TUNE_US  1500000                         /* so long before its start the new song gets its tempo */
#define END_MS   2000                            /* it stopped this near to its end: it ended */
#define TRIES    3                               /* songs in a row that cannot be loaded */
#define LEAVE_MS 8000
#define STANDS_US 400000                         /* a new song that has not started by itself for so long stands still */
#define REST_US  8000000                         /* after the last touch, before it goes on by itself */
#define REST2_US 20000000                        /* the same, when the last touch was on a deck with a song that has not been on yet: somebody prepares something */
#define ANEW_S   20                              /* so long before a mix no other song is loaded because a setting changed */
#define NEAR_MS  45000                           /* so near its end the song does not wait for the rest above */
#define SHORT_US 2000000                         /* but only so long */
#define OVER_MS  20000                           /* it stopped this near to its end, and no hand did it: it ended */
#define HAND_MS  1000                            /* what the hand took goes over to its fader or knob in that time */
#define SWING_MS 700                             /* no volume of ours goes all the way in less, whatever a hand does */
#define FADER_BY 6                               /* so far a fader moved (of 256): a hand did it */
#define LOW_BY   5                               /* the same for LOW */

#define ECHOES   8                               /* FADE_ECHO_TIMES: so many beats an echo is heard */
#define HOME_BEATS 16                            /* range WIDE: one step nearer to its own tempo every four bars, half a percent */
#define HOME_S   20                              /* and none so shortly before a mix */

static int64_t beat_us(uint32_t bpm) { return bpm ? 6000000000LL / bpm : 0; }
static void turn(struct mx_run *m, const struct mx_look *l, int st) { m->dark = 0; m->st = (uint8_t)st; m->t0 = l->now; m->called = m->ordered = m->still = 0; if (st == MXS_READY) m->secs = l->d[m->cur].left_ms / 1000; }
static void own(const struct mx_port *p, int d, int ms) { p->fade(p->c, d, 1, 1, ms); p->tone(p->c, d, 1, 1, ms); }
static void slider(struct mx_run *m, const struct mx_port *p, int d) { if (m->bent & (1 << d)) p->slider(p->c, d); m->bent &= (uint8_t)~(1 << d); }
static int soft(int problem) { return problem >= MXP_FADER1 && problem <= MXP_TRIM2; }     /* a fader: said; all else goes on */
static int deaf(const struct mx_look *l, int d) { return l->d[d].shut || l->d[d].level < MX_DEAF; }
static int mute(const struct mx_run *m, int d) { return m->mute >> d & 1; }
static void ears(struct mx_run *m, const struct mx_look *l)          /* who can be heard, and for how long not */
{
    for (int d = 0; d < 2; d++) {
        const struct mx_deck *k = &l->d[d];
        if (!k->shut && k->level >= MX_GONE) { m->mute &= (uint8_t)~(1 << d); m->down_t[d] = 0; if (k->plays && !deaf(l, d)) m->on[d] = k->rec; }
        else if (!m->down_t[d]) m->down_t[d] = l->now | 1;
        else if (l->now - m->down_t[d] >= MX_MUTE_US) m->mute |= (uint8_t)(1 << d);
    }
}
static int unheard(const struct mx_run *m, const struct mx_look *l) { return l->d[0].plays && l->d[1].plays && mute(m, 0) != mute(m, 1) ? mute(m, 1) : -1; }      /* both run, and nobody hears that one */
static int stuck(const struct mx_look *l, int f) { return (l->problem && !soft(l->problem)) || deaf(l, f); }       /* nobody would hear the new song there: no mix until that is right */
static void pick(struct mx_run *m, const struct mx_look *l) { turn(m, l, MXS_PICK); m->theirs = m->asked = m->planned = m->tries = m->held = m->ran = m->anew = m->waited = m->nosync = m->hurry = m->handed = m->paced_own = m->passed = 0; }

/* ------------------------------ the hand, and off ------------------------------ */
static void take_over(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    float v[2] = { 1, 1 }, b[2] = { 1, 1 }; int lev[2], low[2], nw = !m->cur, deck = l->touch ? l->touched & 1 : -1, was = m->st;
    m->blend = 0; m->quiet = 0;
    for (int d = 0; d < 2 && was >= MXS_START; d++) p->tone(p->c, d, 1, 1, HAND_MS);
    if (was == MXS_START || was == MXS_MIX || was == MXS_OUT) {
        for (int d = 0; d < 2; d++) p->heard(p->c, d, &v[d], &b[d]);
        for (int d = 0; d < 2; d++) if (v[d] <= 0 && d != deck) {      /* it runs unheard: stopped again, nobody has it in hand. Unless it is the only one: then it is heard now */
            if (l->d[!d].plays && l->d[!d].left_ms > END_MS) m->quiet |= (uint8_t)(1 << d); else own(p, d, 300);
            v[d] = b[d] = 1;
        }
        m->blend = v[0] < 1 || v[1] < 1 || b[0] < 1 || b[1] < 1;
        if (m->blend) for (int d = 0; d < 2; d++) if (!(m->quiet & (1 << d)) && v[d] > 0) p->fade(p->c, d, v[d], b[d], ORDER_MS);       /* what was on its way stops here */
    } else if (was == MXS_READY || was == MXS_PICK) { own(p, nw, 20); if (!l->d[nw].plays) slider(m, p, nw); }
    for (int d = 0; d < 2; d++) { lev[d] = l->d[d].level; low[d] = l->d[d].low; }
    mx_hand_take(&m->hand, v, b, lev, low);
    m->last = m->calm = l->now; m->lone = m->cur; m->left = l->d[m->cur].left_ms; m->first = m->wait = 0;
}
static void quiet(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    for (int d = 0; d < 2; d++) if (m->quiet & (1 << d)) {
        if (l->touch && l->touched == d) { m->quiet &= (uint8_t)~(1 << d); m->hand.v0[d] = m->hand.vol[d] = 0; m->blend = 1; continue; }      /* now somebody has it: it stays silent until the fader says more */
        int in = l->d[d].plays || l->d[d].armed;
        if (in || l->now - m->t0 < 400000) { p->fade(p->c, d, 0, 0, 20); if (in && m->still++ % 25 == 0) p->play(p->c, d, 0); }        /* also one that was asked to start just now */
        else { m->quiet &= (uint8_t)~(1 << d); own(p, d, 20); slider(m, p, d); m->still = 0; }
    }
}
static int yours(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)      /* 1 = all is the hand's */
{
    int lev[2], low[2], on[2], ms = (int)((l->now - m->last) / 1000), all;
    m->last = l->now;
    if (m->quiet) quiet(m, l, p);
    for (int d = 0; d < 2; d++) { lev[d] = l->d[d].level; low[d] = l->d[d].low; on[d] = l->d[d].plays || l->now - m->t0 < 400000; }       /* a start may be on its way still */
    all = mx_hand_step(&m->hand, lev, low, on, ms);
    if (m->st == MXS_LEAVE) all = mx_hand_home(&m->hand, ms, LEAVE_MS);
    if (m->blend) for (int d = 0; d < 2; d++) if (!(m->quiet & (1 << d))) p->fade(p->c, d, m->hand.vol[d], m->hand.bass[d], ORDER_MS);
    if (all) m->blend = 0;
    return all && !m->quiet;
}
static int takes(const struct mx_run *m, const struct mx_look *l)          /* this touch makes it the hand's mix; all others help, or only change the plan */
{
    int t = l->touch, on = m->st >= MXS_START;
    if (t == MXT_CUE || t == MXT_LOAD) return on || l->touched == m->cur;
    return t == MXT_PLAY || ((t == MXT_SEARCH || t == MXT_DECK) && on);
}
static void to_hand(struct mx_run *m, const struct mx_look *l, const struct mx_port *p, int touch, int deck)
{
    m->problem = MXP_NONE;                       /* the faders are the hand's now: what was wrong with them is no word any more */
    m->touch = (uint8_t)touch; m->touched = (uint8_t)deck; take_over(m, l, p); turn(m, l, MXS_YOURS);
    p->say(p->c, "yours", deck, touch);
}
static void leave(struct mx_run *m, const struct mx_look *l, const struct mx_port *p, int why)
{
    m->gone_why = (uint8_t)why;
    p->say(p->c, "off", m->st, why);
    if (m->st != MXS_YOURS) take_over(m, l, p);
    turn(m, l, m->blend || m->quiet ? MXS_LEAVE : MXS_OFF);
}

/* --------------------------------- before a mix --------------------------------- */
static void setup(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    int q = unheard(m, l), a = l->d[0].plays && q, b = l->d[1].plays && q != 1, t = l->touched & 1;
    m->first = 0;
    m->problem = l->problem && !soft(l->problem) ? l->problem : a && b ? MXP_TWO : (!a && !b) || (l->down & (1 << b)) ? MXP_PLAY : MXP_NONE;
    if (m->problem == MXP_PLAY && l->touch == MXT_PLAY && !l->d[t].there && !l->d[t].loading) {      /* PLAY on an empty deck: the first song, too */
        m->cur = (uint8_t)!t; m->fails = m->gave_up = 0; m->done = 0; m->problem = 0;
        p->say(p->c, "on, an empty deck", t, 0);
        pick(m, l); m->first = 1;
        return;
    }
    if (m->problem || !l->d[b].there) return;
    m->cur = (uint8_t)b; m->rec[b] = l->d[b].rec; m->fails = m->gave_up = 0; m->touch = 0;
    p->say(p->c, q < 0 ? "on" : "on, the other deck runs unheard", b, 0);
    if (q >= 0 && m->on[q] == l->d[q].rec) m->done = l->d[q].rec;
    m->problem = l->problem;
    pick(m, l);
}
static void wait_for(struct mx_run *m, const struct mx_look *l, const struct mx_port *p) { own(p, !m->cur, 20); slider(m, p, !m->cur); turn(m, l, MXS_SETUP); }       /* the song that played is not there any more, or stopped */
static int fresh(const struct mx_run *m, const struct mx_deck *f) { return f->there && !f->plays && f->rec != m->done && f->pos_ms < f->left_ms / 2; }        /* somebody put it there, and it was not on yet */
static int not_there(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    p->say(p->c, "cannot be loaded", !m->cur, m->fails);
    if (++m->fails >= TRIES) { leave(m, l, p, MXO_LOAD); return IDLE; }
    m->asked = m->ran = 0; m->tries = 1; m->t0 = l->now;
    return IDLE;
}
static int theirs(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)          /* 1 = somebody chooses the next song right now: nothing is asked for on that deck */
{
    int f = !m->cur; const struct mx_deck *k = &l->d[f];
    if (k->hand) {
        if (!m->theirs) { m->theirs = 1; m->last = -1; p->say(p->c, "a song loaded by hand is the next one", f, 0); }
        if ((l->now - m->t0) / 500000 != m->last) { m->last = (l->now - m->t0) / 500000; p->fade(p->c, f, 0, 0, 20); }          /* it may start by itself: unheard until it stands still, as one of ours */
        return 1;
    }
    if (!m->theirs) return 0;
    m->theirs = 0; m->t0 = l->now; m->here = m->last = m->ran = 0;
    if (k->loading || (k->there && k->rec != m->rec[f])) { m->asked = 1; m->rec[f] = k->there ? k->rec : 0; m->tries = m->anew = 0; m->done = 0; }        /* else it came to nothing: as it was */
    else if (m->asked != 1) own(p, f, 20);
    return 0;
}
static int loading(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    int f = !m->cur, rc; const struct mx_deck *k = &l->d[f]; int64_t age;
    if (theirs(m, l, p)) return IDLE;
    age = l->now - m->t0;
    if (m->asked != 1) {
        if ((k->plays || k->armed) && m->ran < 40) {                 /* at its end a deck is still in play: a song loaded onto that would start by itself */
            p->fade(p->c, f, 0, 0, 20);
            if (m->ran++ % 4 == 0) p->play(p->c, f, 0);
            return IDLE;
        }
        if (m->ran) { m->ran = 0; own(p, f, 20); if (!m->asked && !m->tries && !m->anew && fresh(m, k)) m->asked = 3; }      /* it ran unheard and was not on yet: from its beginning */
        if (!m->asked && !m->tries && !m->anew && fresh(m, k)) { m->rec[f] = k->rec; turn(m, l, MXS_READY); return IDLE; }
        if (age < (m->tries ? 500000 : 0)) return IDLE;
        rc = p->load(p->c, f, m->asked == 3 ? MXL_HERE : m->asked == 2 ? MXL_AGAIN : m->tries ? MXL_OTHER : MXL_NEXT);
        m->t0 = l->now; m->here = m->last = 0;
        if (rc > 0) { m->asked = 1; m->rec[f] = p->asked(p->c); m->done = 0; m->anew = 0; p->fade(p->c, f, 0, 0, 20); }
        else if (rc < 0) { turn(m, l, MXS_READY); m->rec[f] = 0; }           /* no next song: this one plays to its end */
        return IDLE;
    }
    if (age / 500000 != m->last / 500000) p->fade(p->c, f, 0, 0, 20);        /* unheard until it stands still */
    m->last = age;
    if (k->there && !k->loading && (k->rec == m->rec[f] || (age > 3000000 && fresh(m, k)))) {          /* or a hand loaded another one */
        if (k->plays || k->armed) {                                  /* AUTO CUE is off: it starts by itself */
            if (m->ran++ % 25 == 0) p->play(p->c, f, 0);
            m->here = 0;
            return m->ran > 1000 ? not_there(m, l, p) : FINE;
        }
        if (!m->here) m->here = l->now;
        if (l->now - m->here < STANDS_US) return FINE;
        m->rec[f] = k->rec; m->tries = 0; m->ran = 0; own(p, f, 20); turn(m, l, MXS_READY);
        return IDLE;
    }
    if (age < (k->loading ? 20000000 : 3000000)) return k->loading && age > 100000 ? FINE * 2 : IDLE;
    own(p, f, 20);
    return not_there(m, l, p);
}
static void plan(struct mx_run *m, const struct mx_look *l)
{
    int c = m->cur, f = !c; const struct mx_deck *o = &l->d[c], *n = &l->d[f];
    static struct mx_song none;
    struct mx_ask a = { .old = l->song[c] ? l->song[c] : &none, .nw = l->song[f] ? l->song[f] : &none, .beat = o->beat, .bpm_x100 = o->known ? o->bpm_x100 : 0, .pos_ms = n->pos_ms,
                        .reach = n->reach, .sync = n->sync && n->led, .style = l->style, .lead_ms = 5000, .plain = m->gave_up > 1, .clash = l->clash, .brief = l->brief, .echo = l->echo,
                        .after = m->after_of == m->rec[c] ? m->after : 0, .now = m->now_of == m->rec[c] };
    int64_t was = m->plan.from; int had = m->planned;
    if (a.old->len_ms > 0 && !a.old->beats) { a.bpm_x100 = MX_CLOCK; a.beat = (int64_t)o->pos_ms * Q / 500; }
    if (m->change != MXC_MIX) { memset(&m->plan, 0, sizeof m->plan); m->plan.kind = MX_END; } else mx_plan(&a, &m->plan);
    m->planned = 1; m->pos_ms = n->pos_ms;
    if (!had || was != m->plan.from) { m->nsoon = 0; m->whole_secs = 0; }
}
/* the old song's beat. One that cannot be read for a moment goes on as it was: the mix goes on with it, and no level stands still or goes back */
static int old_beat(struct mx_run *m, const struct mx_look *l, int64_t *beat, int64_t *us)
{
    const struct mx_deck *o = &l->d[m->cur];
    if (l->song[m->cur] && !l->song[m->cur]->beats && l->song[m->cur]->len_ms > 0) { *us = 500000; *beat = (int64_t)o->pos_ms * Q / 500; return 1; }
    if (o->known && o->bpm_x100) { m->seen = o->beat; m->seen_t = l->now; m->seen_us = beat_us(o->bpm_x100); }
    if (!m->seen_us) return 0;
    *us = m->seen_us; *beat = m->seen + (l->now - m->seen_t) * Q / m->seen_us;
    return 1;
}
static void grip(struct mx_run *m, const struct mx_look *l)          /* a mix begins: where the hands are */
{
    m->mine = m->waits = 0; m->keep = 0; m->mixed = m->fell[0] = m->fell[1] = 0;
    for (int d = 0; d < 2; d++) { m->v[d] = m->v0[d]; m->b[d] = m->b0[d]; m->lev0[d] = m->lev[d] = l->d[d].level; m->low0[d] = m->low[d] = l->d[d].low; m->mid0[d] = l->d[d].mid; m->high0[d] = l->d[d].high; }
}
#include "mix_door.h"
static void undo(struct mx_run *m, const struct mx_port *p) { if (m->ordered) { own(p, !m->cur, 20); slider(m, p, !m->cur); } m->planned = m->ordered = 0; }
static void when(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)         /* MIX NOW and WAIT */
{
    uint32_t rec = m->rec[m->cur];
    int64_t beat, us;
    if ((!l->soon && !l->later) || (!l->d[m->cur].known && (!l->song[m->cur] || l->song[m->cur]->beats)) || !old_beat(m, l, &beat, &us) || (m->ordered && l->soon)) return;
    if (l->soon) { m->now_of = rec; m->after_of = 0; m->gave_up = 0; }
    else { m->after = (m->planned && m->plan.kind != MX_END ? m->plan.kind == MX_FADE ? m->plan.swap : m->plan.from : beat) + 4 * Q; m->after_of = rec; m->now_of = 0; }
    m->held = 0; undo(m, p);
    p->say(p->c, l->soon ? "now" : "later", m->cur, 0);
}
static int comes(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)            /* the next one, now, and nothing else is heard */
{
    m->plan.kind = MX_END;
    if (m->change == MXC_HAND) slider(m, p, !m->cur); else if (!m->paced_own) pace(m, l, p, 0);
    p->play(p->c, !m->cur, 1); turn(m, l, MXS_START); m->called = 1;
    return FINE;
}
static int dark(struct mx_run *m, const struct mx_look *l)           /* the song that was on is not heard any more, and the next one stands there: the hand made it silent, so the hand starts it */
{
    int was = m->dark, f = !m->cur;
    m->dark = mute(m, m->cur) && !stuck(l, f) && !m->first && !m->ordered && m->rec[f] && l->d[f].there && !l->d[f].plays;
    if (m->dark != was) m->planned = 0;                              /* no place is kept for it; and a new one when it is heard again */
    return m->dark;
}
static void passes(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)          /* not at this place then */
{
    if (stuck(l, !m->cur) && !m->passed) { m->passed = 1; p->say(p->c, "nobody would hear the next one: a place goes by", !m->cur, l->problem); }
    m->planned = 0;
}
static int ready(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    int c = m->cur, f = !c; const struct mx_deck *o = &l->d[c], *n = &l->d[f]; int64_t us = 0, left, beat = 0, first;
    int empty = !m->rec[f], change = m->now_of && m->now_of == m->rec[c] ? MXC_MIX : l->change;
    m->problem = l->problem;
    if (n->hand) { undo(m, p); pick(m, l); return FINE; }            /* another one is on its way there: that one is the next (theirs) */
    if (l->touch == MXT_TEMPO && l->touched == f) m->handed = 1;
    if (change != m->change) { undo(m, p); m->change = (uint8_t)change; }
    if (dark(m, l)) {
        m->secs = o->plays ? o->left_ms / 1000 : 0;
        if (l->soon) { p->say(p->c, "PUSH, nothing was heard", f, l->problem); m->dark = 0; return comes(m, l, p); }
        return IDLE;
    }
    if (!o->plays) {                                                 /* it ended, or somebody stopped it */
        if (++m->still < 3) return FINE;
        if (!m->first && o->left_ms > OVER_MS) { wait_for(m, l, p); return IDLE; }
        if (empty) { if (m->still > 60) leave(m, l, p, MXO_LAST); return IDLE; }
        if (m->change == MXC_HAND && !m->first) {                    /* it stands there, and the hand starts it */
            if (m->still > 200) m->still = 200;
            m->secs = 0; m->planned = 0;
            if (n->plays && !(l->down & (1 << f))) to_hand(m, l, p, MXT_PLAY, f);
            return IDLE;
        }
        if (!n->there) { if (!n->loading) { pick(m, l); m->tries = 1; } return IDLE; }
        if (!m->first && deaf(l, f) && !deaf(l, c)) {                /* nobody would hear the other deck: the next song comes on this one */
            p->say(p->c, "stays on this deck", c, l->problem);
            own(p, f, 20); slider(m, p, f); m->done = n->rec; m->cur = (uint8_t)f; pick(m, l); m->first = 1; m->asked = 2;
            return IDLE;
        }
        return comes(m, l, p);
    }
    m->still = 0;
    if (m->first) { m->first = 0; m->rec[c] = o->rec; }              /* there is an old song after all */
    if (!empty && n->there && n->rec != m->rec[f]) {                 /* a hand chose another song: that one, as soon as it stands still */
        undo(m, p); turn(m, l, MXS_PICK); m->asked = 1; m->rec[f] = n->rec; m->gave_up = m->held = m->here = m->last = m->ran = 0; m->tries = 0;
        return IDLE;
    }
    if (n->plays) {
        if (l->down & (1 << f)) { undo(m, p); return IDLE; }         /* only as long as CUE or a pad is held there */
        to_hand(m, l, p, MXT_DECK, f); return IDLE;                  /* somebody started it */
    }
    if (l->anew && !empty && !m->ordered && !m->held && (!m->planned || m->secs > ANEW_S)) { slider(m, p, f); pick(m, l); m->anew = 1; return IDLE; }
    if (empty) { m->secs = o->left_ms / 1000; m->planned = 0; if (l->slow && fresh(m, n)) m->rec[f] = n->rec; return IDLE; }
    if (!n->there) { if (!n->loading) { pick(m, l); m->tries = 1; } return IDLE; }
    if (!l->song[f] || !l->song[c]) { m->secs = o->left_ms / 1000; m->planned = 0; return IDLE; }
    if (m->held) { m->secs = o->left_ms / 1000; m->planned = 0; slider(m, p, f); return IDLE; }
    if (m->planned && (n->pos_ms - m->pos_ms > 20 || m->pos_ms - n->pos_ms > 20)) undo(m, p);        /* a hand put it somewhere else */
    if (!m->planned) plan(m, l);
    if (m->plan.kind == MX_END || (!o->known && !m->plan.clock) || !old_beat(m, l, &beat, &us)) {
        m->secs = o->left_ms / 1000;
        if (m->plan.kind == MX_END && o->left_ms < 3000 && !m->paced_own && m->change != MXC_HAND) { m->paced_own = 1; pace(m, l, p, 0); }       /* it starts when this one is over: by then it has its own tempo */
        if (l->slow) plan(m, l);
        return IDLE;
    }
    left = l->now + ((first = m->plan.kind == MX_FADE ? m->plan.swap : m->plan.from) - beat) * us / Q - m->plan.pre_us - MX_LEAD_US;
    m->secs = (int32_t)((m->plan.from - beat) * us / Q / 1000000);
    if (m->plan.kind == MX_FADE) {                                   /* what comes first: the old one goes down, or the new one runs up to its line */
        int64_t down = l->now + (m->plan.from - beat) * us / Q;
        if (down < left) left = down;
        if (left - l->now > TUNE_US) { if (l->slow && left - l->now > 6000000) plan(m, l); return IDLE; }
        if (left > l->now) return left - l->now < 20000 ? (int)(left - l->now) + 1000 : 20000;
        if (stuck(l, f) || l->now - left > 1000000 || beat >= first) { passes(m, l, p); return IDLE; }
        m->ordered = 1; pace(m, l, p, 0); own(p, f, 20); p->fade(p->c, f, 0, 1, 20);
        m->v0[0] = m->b0[0] = m->b0[1] = 1; m->v0[1] = 0; m->swapped = 0; m->tuned = l->now; m->mid[0] = m->mid[1] = m->high[0] = m->high[1] = 1; m->due = 1;
        grip(m, l); turn(m, l, MXS_MIX);
        return FINE;
    }
    if (m->secs > m->whole_secs) m->whole_secs = m->secs;
    if (left - l->now > TUNE_US) { if (l->slow && left - l->now > 6000000) plan(m, l); return left - l->now > 4 * TUNE_US ? IDLE : 20000; }
    /* close now: of the last readings the one that says "soonest" is the freshest (launch_core.h) */
    if (m->nsoon && (left - m->soon[(m->nsoon - 1) % 16] > 100000 || left - m->soon[(m->nsoon - 1) % 16] < -100000)) { m->planned = 0; return FINE; }       /* the old song jumped */
    if (!m->ordered && l->now - left > 40000) { m->planned = 0; return FINE; }       /* it jumped past the place */
    m->soon[m->nsoon++ % 16] = left;
    for (unsigned i = 0; i < 16 && i < m->nsoon; i++) if (m->soon[i] < left) left = m->soon[i];
    if (stuck(l, f) && !m->ordered) { passes(m, l, p); return IDLE; }
    if (!m->ordered) {
        m->ordered = 1; m->ppm = m->plan.ppm; mx_lock_new(&m->lock);
        pace(m, l, p, m->plan.kind == MX_BLEND ? m->ppm : 0);
        p->fade(p->c, f, 0, m->plan.kind == MX_BLEND ? 0 : 1, 20); if (m->plan.kind == MX_BLEND) p->tone(p->c, f, MX_BACK, 1, 20);
        if (m->plan.kind == MX_ECHO) p->echo(p->c, c, MXE_LISTEN, 0, 1);
    } else if (m->nsoon % 100 == 0) p->fade(p->c, f, 0, m->plan.kind == MX_BLEND ? 0 : 1, 20);
    if (left > l->now) return left - l->now < FINE ? (int)(left - l->now < 200 ? 200 : left - l->now) : FINE;
    float v = 1, b = 1; int no = 0; p->heard(p->c, f, &v, &b);
    if (v > 0 || stuck(l, f) || l->now - left > 40000 || (no = p->play(p->c, f, 1) != 0)) { m->ordered = 1; undo(m, p); m->gave_up += no; p->say(p->c, "no start", (int)((l->now - left) / 1000), l->problem); return IDLE; }       /* too late for this place: at the next one */
    m->v0[0] = m->b0[0] = 1; m->v0[1] = m->b0[1] = 0; m->swapped = 0; m->tuned = 0; m->mid[0] = m->high[0] = m->high[1] = 1; m->mid[1] = MX_BACK; m->due = 0;
    grip(m, l);
    turn(m, l, MXS_START);
    return FINE;
}

/* ------------------------------------ a mix ------------------------------------ */
static void swing(float *v, float to, int ms) { float by = (float)ms / SWING_MS; *v = to > *v + by ? *v + by : to < *v - by ? *v - by : to; }
static float real(float v, int silent, int falls, int ms)            /* what the hand took: v goes to 1, but not while the hand goes down: that would make it louder */
{
    float to = v + (float)ms / HAND_MS;
    return silent || (!falls && to > 1) ? 1 : falls ? v : to;
}
static void feel(struct mx_run *m, const struct mx_look *l)          /* what has a hand moved since the mix began */
{
    for (int d = 0; d < 2; d++) {
        int lev = l->d[d].level - m->lev0[d], low = l->d[d].low - m->low0[d];
        if (lev > FADER_BY || lev < -FADER_BY) m->mine |= (uint8_t)(MXM_FADER << d);
        if (low > LOW_BY || low < -LOW_BY) m->mine |= (uint8_t)(MXM_LOW << d);
        low = l->d[d].mid - m->mid0[d]; int high = l->d[d].high - m->high0[d];
        if (low > LOW_BY || low < -LOW_BY || high > LOW_BY || high < -LOW_BY) m->mine |= (uint8_t)(MXM_TONE << d);
    }
    if ((l->touch == MXT_JOG || l->touch == MXT_TEMPO || l->touch == MXT_SYNC) && l->touched != m->cur) m->mine |= (uint8_t)(MXM_BEATS << !m->cur);
}
/* v and b as the mix wants them: the hand's part of it instead, and the old song stays as long as the new one is not heard */
static void share(struct mx_run *m, const struct mx_look *l, float v[2], float b[2])
{
    int c = m->cur, f = !c, ms = m->mixed ? (int)((l->now - m->mixed) / 1000) : 0; float out = 0, by;
    if (ms > 200) ms = 200;
    m->mixed = l->now; by = (float)ms / 2000; feel(m, l);
    m->keep = deaf(l, f) ? (m->keep + by > 1 ? 1 : m->keep + by) : m->keep - by < 0 ? 0 : m->keep - by;
    if ((m->mine & (MXM_FADER << c)) && l->d[c].level < m->lev0[c]) out = 1 - (float)l->d[c].level / (float)m->lev0[c];        /* the hand brings the old one out: the new one comes up by the same share */
    v[0] += (1 - v[0]) * m->keep; b[0] += (1 - b[0]) * m->keep;
    v[1] += (1 - v[1]) * out; b[1] += (1 - b[1]) * out;
    for (int i = 0; i < 2; i++) {
        int d = i ? f : c;
        if (l->d[d].level < m->lev[d]) m->fell[d] = l->now;
        if (m->mine & (MXM_FADER << d)) m->v[i] = real(m->v[i], l->d[d].level <= 0, l->now - m->fell[d] < 200000, ms); else swing(&m->v[i], v[i], ms ? ms : 1);
        if (m->mine & (MXM_LOW << d)) m->b[i] = real(m->b[i], 0, l->d[d].low < m->low[d], ms); else m->b[i] = b[i];
        v[i] = m->v[i]; b[i] = m->b[i]; m->lev[d] = l->d[d].level; m->low[d] = l->d[d].low;
    }
}
static void not_in_time(struct mx_run *m, const struct mx_look *l, const struct mx_port *p, const char *why)      /* no mix: the old song simply plays on */
{
    int c = m->cur, f = !c;
    p->say(p->c, why, f, m->lock.off);
    own(p, c, m->st == MXS_MIX ? 1000 : 300); p->fade(p->c, f, 0, 0, 50);
    m->gave_up++; m->quiet = (uint8_t)(1 << f); m->blend = 0;
    pick(m, l); m->asked = 1; m->rec[f] = l->d[f].rec; m->here = m->last = 0;            /* it is not loaded again: it is stopped, and the next mix is planned from where it stands */
}
static void follow(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)       /* the beats */
{
    const struct mx_deck *o = &l->d[m->cur], *n = &l->d[!m->cur]; int64_t by, us = beat_us(n->bpm_x100);
    if (!o->known || !n->known || !o->plays || !n->plays || !us || (m->mine & (MXM_BEATS << !m->cur))) return;
    if (m->st == MXS_START) in_step(m, l);
    by = (n->beat - mx_beat_of(&m->plan, o->beat)) * us / Q;
    if (by > 2000000) by = 2000000;
    if (by < -2000000) by = -2000000;
    m->lock.step = n->step; m->lock.want = m->ppm; m->lock.fast = m->st == MXS_START ? 2 : m->v[1] < .35f;
    m->lock.room = n->reach ? n->reach - (m->ppm < 0 ? -m->ppm : m->ppm) : 0; if (n->reach && m->lock.room < 1000) m->lock.room = 1000;
    int feed = mx_lock_feed(&m->lock, l->now, (int32_t)by), h = m->plan.half; int32_t was = m->ppm;
    if (n->own_x100 && l->now - m->paced > 500000) {                 /* a song played by hand: its tempo wanders, and the other one goes with it */
        int64_t ppm = (int64_t)o->bpm_x100 * (h == 2 ? 2000000 : h == 1 ? 500000 : 1000000) / n->own_x100 - 1000000;
        if (ppm - was > 150 || was - ppm > 150) m->ppm = ppm > MX_MOST + 5000 ? MX_MOST + 5000 : ppm < -MX_MOST - 5000 ? -MX_MOST - 5000 : (int32_t)ppm;
        m->paced = l->now;
    }
    if ((feed || m->ppm != was) && !n->sync) p->tempo(p->c, !m->cur, m->sent = m->ppm + m->lock.tune);
    m->locked = m->lock.locked;
}
/* a song that plays on in a tempo that is not its own: back to it, by itself or in steps on the bars */
static void homeward(struct mx_run *m, const struct mx_look *l, const struct mx_port *p, int d)
{
    if (p->home(p->c, d) || !m->sent) return;
    int32_t s = l->d[d].step ? l->d[d].step : 5000; m->away = (m->sent + (m->sent < 0 ? -s : s) / 2) / s * s; m->away_of = l->d[d].rec; m->away_bar = -1;
}
static void nearer(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    int c = m->cur, one; const struct mx_deck *o = &l->d[c], *n = &l->d[!c]; int64_t bar; int32_t to, s = o->step ? o->step : 5000;
    if (!m->away) return;
    if (o->rec != m->away_of || o->sync || !o->plays || (l->touch && l->touched == c && (l->touch == MXT_TEMPO || l->touch == MXT_SYNC))) { m->away = 0; return; }        /* the hand has it, or another song is there */
    if (!o->known || !l->song[c] || n->plays || m->ordered || (m->planned && m->plan.kind != MX_END && m->secs < HOME_S)) return;
    one = l->song[c]->lines ? l->song[c]->line[0] % 4 : 0; bar = (o->beat - (int64_t)one * Q) / (HOME_BEATS * (int64_t)Q);
    if (m->away_bar < 0 || bar == m->away_bar) { m->away_bar = bar; return; }
    m->away_bar = bar; to = m->away > s ? m->away - s : m->away < -s ? m->away + s : 0;
    if (m->st == MXS_READY && l->song[!c] && l->song[!c]->bpm_x100) {        /* the next song has this tempo: it stays */
        double nw = l->song[!c]->bpm_x100, own = o->own_x100, a = own * (1 + m->away * 1e-6) - nw, b = own * (1 + to * 1e-6) - nw;
        if (a * a < b * b && a * a < nw * nw * MX_FAR * MX_FAR * 1e-12) return;
    }
    m->away = to; p->tempo(p->c, c, to);
    if (!to) p->say(p->c, "its own tempo again", c, 0);
    if (m->st == MXS_READY) m->planned = 0;
}
static void tail(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)         /* an echo that sounds: the hand's fader is still the hand's */
{
    int lev = l->d[m->tail_of].level;
    if (!m->tail) return;
    if (l->now >= m->tail) { m->tail = 0; p->echo(p->c, m->tail_of, MXE_OFF, 0, 0); return; }
    if (lev != m->tail_lev) { m->tail_lev = lev; p->echo(p->c, m->tail_of, MXE_LEVEL, 0, l->d[m->tail_of].shut ? 0 : m->tail0 > 0 ? (float)lev / (float)m->tail0 : 0); }
}
static void over(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)         /* the new song is the one that plays now */
{
    int c = m->cur, f = !c;
    m->done = l->d[c].there ? m->rec[c] : 0; m->rec[f] = l->d[f].rec; m->cur = (uint8_t)f;
    if ((m->bent & (1 << f)) && m->sent && !(m->mine & (MXM_BEATS << f))) homeward(m, l, p, f);         /* a tempo the hand has set stays */
    m->bent &= (uint8_t)~(1 << f); m->mine = m->waits = 0;
    m->gave_up = m->fails = m->first = 0; m->locked = 0;
    pick(m, l);
}
static int started(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    int c = m->cur, f = !c; const struct mx_deck *o = &l->d[c], *n = &l->d[f]; int64_t age = l->now - m->t0;
    if (m->plan.kind == MX_END) {
        if (n->plays) { own(p, f, 20); m->ends++; over(m, l, p); return IDLE; }
        if (age > 1000000 && age < 5000000) { if (!m->still) p->play(p->c, f, 1); m->still = (uint8_t)((m->still + 1) % 200); }
        if (age > 5000000) {                                         /* it does not start: another one */
            int first = m->first;
            if (++m->fails >= TRIES) { leave(m, l, p, MXO_START); return FINE; }
            p->say(p->c, "did not start", f, m->fails);
            p->play(p->c, f, 0); pick(m, l); m->tries = 1; m->first = (uint8_t)first;
        }
        return FINE;
    }
    if (!o->plays) {                                                 /* the old one is gone before its time */
        if (++m->still < 3) return FINE;
        own(p, f, 200); if (n->plays) { m->changes++; over(m, l, p); } else { m->plan.kind = MX_END; m->still = 0; p->play(p->c, f, 1); }
        return FINE;
    }
    if (!n->plays) { if (age > 1000000) not_in_time(m, l, p, "did not start"); return FINE; }
    int64_t beat = 0, us = 0; old_beat(m, l, &beat, &us);
    int64_t way = (m->plan.from - beat) * us / Q;
    if (o->known && (m->plan.kind == MX_BLEND ? way > 60000000 : way < -500000 || way > m->plan.pre_us + 1000000)) {         /* a blend waits for the beats, see door() */ not_in_time(m, l, p, "the old song jumped"); m->gave_up--; return IDLE; }
    feel(m, l);
    if (age / 500000 != m->last / 500000) { p->fade(p->c, f, 0, m->plan.kind == MX_BLEND ? 0 : 1, 20); if (m->plan.kind == MX_ECHO) p->echo(p->c, c, MXE_LISTEN, 0, 1); }        /* a sign of life */
    m->last = age;
    if (m->plan.kind == MX_BLEND) {
        follow(m, l, p);
        if (beat < m->plan.from || !door(m, l, p, beat, us)) return 20000;
        turn(m, l, MXS_MIX); m->tuned = l->now - age; m->apart = l->now;
        return FINE;
    }
    if (way > (m->plan.kind == MX_ECHO ? 24000 : 12000)) return way > 32000 ? FINE : 1000;
    if (m->plan.kind == MX_ECHO && !m->called && stuck(l, f)) { not_in_time(m, l, p, "nobody would hear the next one"); m->gave_up--; return IDLE; }
    if (!m->called) { m->called = 1; own(p, f, 20); }                /* the new one first, then the old one goes */
    if (way > 0 && m->plan.kind != MX_ECHO) return 1000;
    if (m->plan.kind == MX_ECHO) {                                   /* one goes up and the other down in the last 20 ms before the line: on it only the new one's first beat sounds */
        p->echo(p->c, c, MXE_GO, (int)us, 1);
        m->tail = l->now + ECHOES * us + 100000; m->tail_of = (uint8_t)c; m->tail0 = m->tail_lev = o->level;
    }
    p->fade(p->c, c, 0, 1, 25);
    m->changes++; turn(m, l, MXS_OUT);
    return FINE;
}
static void toned(struct mx_run *m, const struct mx_port *p, const float mid[2], const float high[2], int ms)
{
    for (int i = 0; i < 2; i++) {
        int d = i ? !m->cur : m->cur, hand = m->mine & (MXM_TONE << d);
        swing(&m->mid[i], hand ? 1 : mid[i], ms); swing(&m->high[i], hand ? 1 : high[i], ms);
        p->tone(p->c, d, m->mid[i], m->high[i], ORDER_MS);
    }
}
static int fading(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)        /* the old song goes down over some bars; the new one starts so that its line falls on swap */
{
    int c = m->cur, f = !c; const struct mx_deck *o = &l->d[c], *n = &l->d[f]; float v[2] = { 0, 0 }, b[2] = { 1, 1 }; int64_t beat = 0, us = 0, way;
    if (!o->plays || !old_beat(m, l, &beat, &us)) {                  /* it is over sooner */
        if (++m->still < 3) return FINE;
        own(p, f, 200); m->mixes++;
        if (n->plays) turn(m, l, MXS_OUT); else { if (m->due) p->play(p->c, f, 1); m->mixes--; m->plan.kind = MX_END; turn(m, l, MXS_START); }
        return FINE;
    }
    m->still = 0; way = (m->plan.swap - beat) * us / Q;
    m->x = (float)(beat - m->plan.from) / (float)(m->plan.to - m->plan.from); m->swap_x = (float)(m->plan.swap - m->plan.from) / (float)(m->plan.to - m->plan.from);
    m->swap_bars = (int32_t)((m->plan.swap - beat + 4 * Q - 1) / (4 * Q)); m->end_bars = (int32_t)((m->plan.to - beat + 4 * Q - 1) / (4 * Q));
    if (m->due && way <= m->plan.pre_us + MX_LEAD_US) {
        if (stuck(l, f) || p->play(p->c, f, 1)) { not_in_time(m, l, p, "no start"); return IDLE; }        /* the old one comes back up */
        m->due = 0; m->tuned = l->now;
    }
    if (!m->due && !n->plays && l->now - m->tuned > 1000000) { not_in_time(m, l, p, "stopped in the mix"); return IDLE; }
    mx_fading(&m->plan, beat, &v[0], &b[0]); v[0] *= m->v0[0];
    if (way <= ORDER_MS * 1000 && n->plays) { if (!m->swapped) { m->swapped = 1; if (!(m->mine & (MXM_FADER << f))) m->v[1] = 1; } v[1] = 1; }
    if (!m->swapped && m->due) { m->mine &= (uint8_t)~(MXM_FADER << f); m->lev0[f] = l->d[f].level; }        /* a fader that is put right before it begins */
    share(m, l, v, b);
    if (!m->swapped) m->v[1] = v[1] = 0;
    p->fade(p->c, c, v[0], b[0], ORDER_MS); p->fade(p->c, f, v[1], b[1], m->swapped ? ORDER_MS : 20);
    int up = (m->mine & (MXM_FADER << c)) != 0;
    m->waits = beat < m->plan.to ? MXN_NONE : m->keep > 0 ? MXN_NEW : up && o->level >= MX_GONE ? MXN_OLD : MXN_NONE;
    if (beat >= m->plan.to && m->swapped && !m->waits) { p->fade(p->c, c, 0, 0, ORDER_MS); own(p, f, ORDER_MS); m->mixes++; turn(m, l, MXS_OUT); }
    return way > 0 && way < 200000 ? FINE : 40000;
}
static int mix(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    int c = m->cur, f = !c; const struct mx_deck *o = &l->d[c], *n = &l->d[f]; float v[2], b[2], mid[2], high[2]; int64_t us = 0, beat = 0;
    if (m->plan.kind == MX_FADE) return fading(m, l, p);
    if (!o->plays || !n->plays) {
        if (++m->still < 3) return FINE;
        if (!n->plays) { not_in_time(m, l, p, "stopped in the mix"); return IDLE; }          /* the old one comes back up */
        own(p, f, 300); m->mixes++; turn(m, l, MXS_OUT);
        return FINE;
    }
    m->still = 0;
    follow(m, l, p);
    int known = old_beat(m, l, &beat, &us);
    m->x = (float)(beat - m->plan.from) / (float)(m->plan.to - m->plan.from);
    if (m->v[1] < .35f && !m->swapped) m->lock.worst = 0;           /* it counts from where the new one is louder than -9 dB */
    m->swap_x = (float)(m->plan.swap - m->plan.from) / (float)(m->plan.to - m->plan.from);
    m->swap_bars = (int32_t)((m->plan.swap - beat + 4 * Q - 1) / (4 * Q)); m->end_bars = (int32_t)((m->plan.to - beat + 4 * Q - 1) / (4 * Q));
    int32_t off = m->lock.off < 0 ? -m->lock.off : m->lock.off;
    if (m->locked || off < MX_LOST_US || m->mine) m->apart = l->now;
    else if (known && !m->hurry && m->x < .5f && l->now - m->apart > 3000000) sooner(m, p, beat);        /* what has begun is finished */
    if (!known) return 20000;                                        /* never: it was known when the mix began */
    int64_t start, end, target = beat + (int64_t)ORDER_MS * 1000 * Q / us;
    mx_bass_window(&m->plan, &start, &end);
    float span = (float)(m->plan.to - m->plan.from);
    float pivot = (float)(start + (end - start) / 2 - m->plan.from) / span;
    /* Keep the outgoing volume up when the incoming bass is late. Both gains use the same clock. */
    if (pivot > m->swap_x) m->swap_x = pivot < .95f ? pivot : .95f;
    mx_curve(mx_even((float)(target - m->plan.from) / span, m->swap_x), v);
    v[0] *= m->v0[0]; v[1] = m->v0[1] + (1 - m->v0[1]) * v[1];
    float part = target <= start ? 0 : target >= end ? 1 : (float)(target - start) / (float)(end - start);
    if (part >= .5f) m->swapped = 1;
    /* The channel faders already reduce both tracks at the midpoint. Use the same
     * curved law for LOW to avoid a second 6 dB cut from a linear crossfade. */
    mx_curve(part, b);
    b[0] *= m->b0[0];
    b[1] = m->b0[1] + (1 - m->b0[1]) * b[1];
    mx_tone(m->x, m->swap_x, mid, high); if (m->keep > 0) mid[0] = high[0] = 1;
    toned(m, p, mid, high, m->mixed && l->now - m->mixed < 200000 ? (int)((l->now - m->mixed) / 1000) : 40);
    share(m, l, v, b);
    p->fade(p->c, c, v[0], b[0], ORDER_MS); p->fade(p->c, f, v[1], b[1], ORDER_MS);
    int up = (m->mine & (MXM_FADER << c)) != 0, down = up && o->level < MX_GONE && v[1] >= 1;       /* the hand has the old song: it goes when the hand says so, sooner or later */
    m->waits = beat < m->plan.to || down ? MXN_NONE : m->keep > 0 ? MXN_NEW : up && o->level >= MX_GONE ? MXN_OLD : MXN_NONE;
    if ((beat >= m->plan.to || down) && !m->waits) { p->fade(p->c, c, 0, 0, ORDER_MS); own(p, f, ORDER_MS); m->mixes++; turn(m, l, MXS_OUT); }
    return 40000;
}
static int out(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    int c = m->cur, f = !c; float v = 1; int64_t age = l->now - m->t0;
    if (!l->d[c].plays) { if (++m->still < 3) return FINE; own(p, c, 20); own(p, f, 200); over(m, l, p); return IDLE; }
    m->still = 0;
    p->fade(p->c, c, 0, m->plan.kind == MX_BLEND || m->plan.kind == MX_FADE ? 0 : 1, 25); own(p, f, 200);
    p->heard(p->c, c, &v, 0);
    if (v <= 0 && age / 2000000 >= m->called) { p->play(p->c, c, 0); m->called++; }        /* silent: stopped as PAUSE does it, and once more if that did not work */
    return 20000;
}
static void carry_on(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)     /* YOUR MIX is over */
{
    int q = unheard(m, l), a = l->d[0].plays, b = l->d[1].plays, one = q >= 0 ? !q : a != b ? b : m->lone, over = !a && !b && m->left <= END_MS;
    m->problem = l->problem;
    if (m->quiet || (m->problem && !soft(m->problem))) return;       /* a fader that is down matters when the next mix begins, and is said until then */
    if (m->blend && a && b && l->d[m->cur].known && m->plan.kind == MX_BLEND) {                  /* go on from where it is: to the planned end, or four bars */
        int64_t beat = l->d[m->cur].beat, bar = 4 * Q, near = m->plan.from + ((beat - m->plan.from) / bar + 5) * bar;
        for (int d = 0; d < 2; d++) { int i = d != m->cur; m->v0[i] = m->hand.vol[d]; m->b0[i] = m->hand.bass[d]; }
        m->plan.from = beat; if (m->plan.to < near) m->plan.to = near;
        if (!m->swapped && m->plan.swap < beat + bar) m->plan.swap = beat + ((m->plan.to - beat) / 2 / bar) * bar;
        turn(m, l, MXS_MIX); m->tuned = l->now; m->touch = 0; m->mid[0] = m->mid[1] = m->high[0] = m->high[1] = 1; grip(m, l);
        return;
    }
    if (m->blend) return;
    m->touch = m->beside = 0;
    if (a != b && one != m->cur) m->done = l->d[m->cur].rec;         /* the hand has changed over: the song that was on is not the next one, too */
    if (q >= 0 && m->on[q] == l->d[q].rec) m->done = l->d[q].rec;
    if ((a != b || q >= 0 || over) && l->d[one].there) {
        m->cur = (uint8_t)one; m->rec[one] = l->d[one].rec; m->fails = m->gave_up = 0; if (m->bent & (1 << one)) homeward(m, l, p, one); m->bent &= (uint8_t)~(1 << one); pick(m, l);
        if (q >= 0 && m->done != l->d[q].rec) m->asked = 3;          /* it was only in the headphones, however far it is: that one, from its beginning */
    }
    else turn(m, l, MXS_SETUP);
}
static void alone(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)        /* the hand has everything: is it done? */
{
    int q = unheard(m, l), a = l->d[0].plays && q, b = l->d[1].plays && q != 1; int64_t rest;
    m->wait = m->beside = 0;
    if (l->down) m->calm = l->now;
    if (a || b) { m->lone = (uint8_t)(b && !a); m->left = l->d[m->lone].left_ms; if (a && b && l->d[1].left_ms > m->left) m->left = l->d[m->lone = 1].left_ms; }
    if (a && b) return;
    if (a == b && m->left > END_MS) return;                          /* somebody stopped it */
    if (q >= 0 && m->on[q] != l->d[q].rec && m->left > NEAR_MS) { m->beside = (uint8_t)(q + 1); return; }        /* somebody listens to the next one in the headphones: it is theirs until it is needed, or PUSH */
    rest = a == b ? 1000000 : q >= 0 ? l->d[q].side ? REST2_US : REST_US :          /* behind the crossfader it may be back in a moment: a long cut */ m->touched == m->lone || m->lone != m->cur || l->d[!m->lone].rec == m->done ? REST_US : REST2_US;
    rest = m->calm + (m->left < NEAR_MS && rest > SHORT_US ? SHORT_US : rest) - l->now;
    if (rest > 0) m->wait = (uint8_t)(rest / 1000000 + 1);
    else { p->say(p->c, "goes on", m->lone, m->left / 1000); carry_on(m, l, p); }
}

static int gone(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)          /* another song is on the deck that played */
{
    if (l->d[m->cur].there && l->d[m->cur].rec == m->rec[m->cur]) return 0;
    wait_for(m, l, p);
    return 1;
}
int mx_step(struct mx_run *m, const struct mx_look *l, const struct mx_port *p)
{
    if (m->st == MXS_OFF) {
        if (!l->want || l->off) return IDLE;
        memset(m, 0, sizeof *m); turn(m, l, MXS_SETUP);
    }
    if ((!l->want || l->off) && m->st != MXS_LEAVE) leave(m, l, p, l->off);
    ears(m, l); tail(m, l, p); if (m->st == MXS_PICK || m->st == MXS_READY) nearer(m, l, p);
    if (l->touch && m->st >= MXS_PICK && m->st <= MXS_OUT) {
        m->calm = l->now;
        if (takes(m, l)) to_hand(m, l, p, l->touch, l->touched);
    } else if (l->touch && m->st == MXS_YOURS) { m->calm = l->now; m->wait = 0; m->touched = l->touched; }
    switch (m->st) {
    case MXS_SETUP: setup(m, l, p); return IDLE;
    case MXS_PICK:
        if (m->quiet) { quiet(m, l, p); return 20000; }
        if (!m->first && gone(m, l, p)) return IDLE;
        if (!m->first && !l->d[m->cur].plays && l->d[m->cur].left_ms > OVER_MS && ++m->called > 60) { wait_for(m, l, p); return IDLE; }       /* somebody stopped it; at its end the next one is waited for */
        return loading(m, l, p);
    case MXS_READY:
        if (!m->first && gone(m, l, p)) return IDLE;
        if ((l->hold && !m->ordered) || (l->push && m->held)) { m->held = !m->held; p->say(p->c, m->held ? "stays on this song to its end" : "mixes again", m->cur, 0); }
        else if (l->push && !m->ordered) { pick(m, l); m->tries = 1; return IDLE; }          /* another song */
        if (!m->dark) when(m, l, p);
        return ready(m, l, p);
    case MXS_START: return started(m, l, p);
    case MXS_MIX:   return mix(m, l, p);
    case MXS_OUT:   return out(m, l, p);
    case MXS_YOURS: if (m->problem && m->problem != l->problem) m->problem = MXP_NONE;      /* it is put right */
                    if (yours(m, l, p)) alone(m, l, p); if (l->push && m->st == MXS_YOURS) carry_on(m, l, p); return m->blend || m->quiet ? 40000 : IDLE;
    case MXS_LEAVE: if (yours(m, l, p)) { own(p, 0, 20); own(p, 1, 20); turn(m, l, MXS_OFF); } return 40000;
    }
    return IDLE;
}
