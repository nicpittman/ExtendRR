/* dc_sync.c -- ExtendRR, deck C: in time with the deck that plays. See dc_sync.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "dc_sync.h"

#define ONE     65536
#define BAR     (4 * ONE)
#define LEAD_US 1000000                          /* it needs so long to be brought into time */
#define OPEN_US 20000                            /* the volume opens so long before the bar: we look every 10 ms */
#define RING_US 180000                           /* what is made already is heard first: so long until a bend shows */
#define UNHEARD 30000                            /* bend, % x 1000 */
#define BY_HAND 12000
#define NUDGE   42000                            /* the most a hand on the wheel gets, as on decks 1 and 2 */
#define GENTLE  1000                             /* by itself, while it is heard */
#define SOFT    2500                             /* to the beat of another MASTER */
#define SOFT_RATE 1000                           /* and to its tempo: % x 1000 a second */
#define NEAR    (ONE / 24)                       /* about 20 ms at 125 BPM */
#define STEP_FROM 20000                          /* us beside the beat: less is made up by running faster or slower */
#define STEP_WAIT 1000000                        /* so long it may take until it is heard: Master Tempo has read on already */
#define TOUCH   30000                            /* us beside the beat: a hand that was on it. Its first beat is not cut then */
#define JUMP_US 50000                            /* from a jump to its first sound, before a start has shown it */

static int64_t mod(int64_t v, int64_t m) { v %= m; return v < 0 ? v + m : v; }
static int64_t half(int64_t v, int64_t m) { return mod(v + m / 2, m) - m / 2; }          /* to the nearest: -m/2 .. m/2 */
static int64_t us_of(int64_t q16, uint32_t bpm) { return q16 * 91553 / bpm; }      /* 60e8 / 65536 = 91552.7; bpm x 100 */
static int64_t q16_of(int64_t us, uint32_t bpm) { return us * bpm / 91553; }
static int32_t frames(int64_t us, int32_t tempo) { return (int32_t)(us * 441 / 10000 * (100000 + tempo) / 100000); }     /* of the song, in so much time */
static int64_t in_bar(int64_t q16, uint32_t bar) { return bar ? (int64_t)(bar - 1) * ONE + mod(q16, ONE) : mod(q16, ONE); }

int dc_sync_match(uint32_t room, uint32_t bpm, int32_t *tempo, int *k2)
{
    int64_t want = 2 * (int64_t)room; int k = 2;
    if (!room || !bpm) return -1;
    while (want > 3 * (int64_t)bpm && k > 1) { want /= 2; k /= 2; }
    while (want * 3 < 4 * (int64_t)bpm && k < 4) { want *= 2; k *= 2; }
    *tempo = (int32_t)((want * 50000 + bpm / 2) / bpm - 100000); *k2 = k;
    return *tempo <= -20000 || *tempo >= 20000 ? -1 : 0;
}
static void begin(struct dc_sync *s, const struct dc_look *l, uint32_t bpm, int32_t cue, int32_t tempo, struct dc_do *o)
{
    int32_t jump = s->jump_us;
    memset(s, 0, sizeof *s); memset(o, 0, sizeof *o);
    s->jump_us = jump < 5000 || jump > 150000 ? JUMP_US : jump;
    s->st = DC_S_FREE; s->k2 = 2; s->tempo = s->goal = tempo; s->bpm = (int32_t)bpm; s->cue = cue; s->was_us = l->us; s->unit = ONE; s->room_bpm = l->room_bpm;
    o->play_set = o->seek_set = o->volume_set = o->volume = 1; o->seek = cue; o->bend_set = 1;
}
int dc_sync_now(struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, uint32_t bpm, int32_t from, int32_t tempo, int made, struct dc_do *o)
{
    uint32_t bar = 0; int64_t c = 0; int k2 = 2; int32_t t = 0;
    begin(s, l, bpm, from, tempo, o);
    o->seek_set = !made;
    if (!l->room || dc_sync_match(l->room_bpm, bpm, &t, &k2)) return 0;
    s->k2 = k2; s->tempo = s->goal = t; o->tempo = t;
    if (t != tempo) { o->tempo_set = o->seek_set = 1; made = 0; }
    if (!g || bm_grid_at(g, from, &c, &bar)) return 0;           /* no beats: at least its tempo */
    int64_t e = half(l->room_q16 - c * 2 / k2, ONE), at = ONE / 4, touch = q16_of(TOUCH, l->room_bpm), jump = q16_of(s->jump_us, l->room_bpm);
    #define EITHER if (k2 == 4 && (e > at || e < -at)) { s->cue_q16 = s->cue_q16 ? 0 : ONE; e = half(e + ONE / 2, ONE); }          /* two of its beats to one: either will do */
    EITHER
    if (made && e <= touch && e >= -touch) s->shift_us = us_of(e, l->room_bpm);
    else { e = half(e + jump, ONE); EITHER s->fresh = 1; o->seek_set = 1; o->seek = from + frames(us_of(e, l->room_bpm), t); }
    #undef EITHER
    s->st = DC_S_LOCKED; s->align = 1; s->quiet_us = l->us + 20000;
    return 1;
}
int dc_sync_start(struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, uint32_t bpm, int32_t cue, int32_t tempo, struct dc_do *o)
{
    uint32_t bar = 0; int64_t c = 0; int k2 = 2; int32_t t = 0;
    begin(s, l, bpm, cue, tempo, o);
    if (!l->room || dc_sync_match(l->room_bpm, bpm, &t, &k2)) return 0;
    if (!g || bm_grid_at(g, cue, &c, &bar)) { s->k2 = k2; s->tempo = s->goal = t; o->tempo_set = 1; o->tempo = t; return 0; }          /* no beats: at least its tempo */
    s->st = DC_S_COMING; s->k2 = k2; s->tempo = s->goal = t; s->unit = bar && l->room_bar ? BAR : ONE; s->cue_q16 = c; s->lag_us = 50000;
    int64_t left = mod(in_bar(c, bar) * 2 / k2 - in_bar(l->room_q16, l->room_bar), s->unit), least = q16_of(LEAD_US, l->room_bpm);
    while (left < least) left += s->unit;
    s->at = l->room_q16 + left; s->left_us = us_of(left, l->room_bpm);
    s->quiet_us = l->us + 60000;
    o->tempo_set = 1; o->tempo = t; o->volume = 0; o->seek = cue - frames(s->left_us - s->lag_us, t);
    return 1;
}
void dc_sync_alone(struct dc_sync *s, int64_t us, uint32_t bpm, int32_t cue, int32_t tempo)
{
    struct dc_look l = { .us = us }; struct dc_do o;
    begin(s, &l, bpm, cue, tempo, &o);
}
void dc_sync_push(struct dc_sync *s, int64_t us)
{
    if (s->st == DC_S_COMING || s->st == DC_S_OFF) return;
    s->shift_us += us; s->kept_us += us; s->gentle = 3; s->n = 0; s->sum = 0; s->align = s->fresh = s->step = 0;
}
void dc_sync_tempo(struct dc_sync *s, int32_t tempo) { s->tempo = s->goal = tempo; s->align = 0; if (s->st == DC_S_LOCKED) s->st = DC_S_FREE; }
int dc_sync_again(struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, uint32_t bpm, int how, struct dc_do *o)
{
    int32_t t; int k2, soft = how == DC_A_SOFT;
    memset(o, 0, sizeof *o);
    if (!l->room || s->st == DC_S_OFF || dc_sync_match(l->room_bpm, bpm, &t, &k2)) return -1;
    if (s->st == DC_S_COMING) return 0;                          /* on its way there */
    s->bpm = (int32_t)bpm; s->k2 = k2; s->room_bpm = l->room_bpm; s->at = s->cue_q16 = 0; s->kept_us = s->shift_us = s->sum = 0; s->n = 0;
    s->soft = (uint8_t)soft; s->step = how == DC_A_STEP; s->goal = t; s->was_us = l->us; s->fresh = 0;
    if (!soft && s->tempo != t) { s->tempo = t; o->tempo_set = 1; o->tempo = t; }
    if (s->bend) { s->bend = 0; o->bend_set = 1; o->bend = 0; }
    s->quiet_us = l->us + RING_US; s->align = g != NULL; s->st = g ? DC_S_LOCKED : DC_S_FREE;
    return !g;
}

static void bend(struct dc_sync *s, const struct dc_look *l, int64_t dt, struct dc_do *o)
{
    int32_t most = s->st == DC_S_COMING ? UNHEARD : s->gentle == 3 ? NUDGE : s->gentle == 2 ? SOFT : s->gentle ? GENTLE : BY_HAND, b = 0;
    s->shift_us -= s->bend * dt / 100000;
    if (s->shift_us > 150 || s->shift_us < -150) {
        int64_t v = s->shift_us * 100000 / 40000;                /* gone in 40 ms, if that is not too fast */
        b = (int32_t)(v > most ? most : v < -most ? -most : v);
    } else if (s->bend) { s->quiet_us = l->us + RING_US; s->shift_us = 0; }
    if (b != s->bend) { s->bend = b; o->bend_set = 1; o->bend = b; }
}
static int32_t middle(const int32_t *e, int n)
{
    int32_t a[7];
    memcpy(a, e, (size_t)n * sizeof *a);
    for (int i = 1; i < n; i++) for (int k = i; k > 0 && a[k] < a[k - 1]; k--) { int32_t t = a[k]; a[k] = a[k - 1]; a[k - 1] = t; }
    return a[n / 2];
}
static void coming(struct dc_sync *s, const struct dc_look *l, int64_t dt, struct dc_do *o)
{
    if (!l->room) {                                              /* the room stopped: nothing to wait for */
        s->st = DC_S_FREE; s->shift_us = 0;
        o->seek_set = o->volume_set = o->volume = 1; o->seek = s->cue;
        return;
    }
    int64_t left = us_of(s->at - l->room_q16, l->room_bpm), jump = q16_of(s->left_us - dt - left, l->room_bpm);
    if (jump > ONE / 2 || jump < -ONE / 2) {                     /* the room jumped, a loop or a hot cue: the bar that is nearest to where we were */
        s->at += (jump - half(jump, s->unit)); left = us_of(s->at - l->room_q16, l->room_bpm);
        while (left < LEAD_US * 6 / 10) { s->at += s->unit; left += us_of(s->unit, l->room_bpm); }
        s->n = 0;
    }
    s->left_us = left;
    if (left <= OPEN_US) { s->st = DC_S_LOCKED; s->n = 0; s->gentle = 1; o->volume_set = o->volume = 1; return; }
    if (!l->moves || l->us < s->quiet_us || s->shift_us) return;
    int32_t off = s->cue - frames(left, s->tempo) - l->pos;      /* so many frames it is behind */
    s->e[s->n++] = (int32_t)((int64_t)off * 10000 / 441 * 100000 / (100000 + s->tempo));
    if (s->n < 7) return;
    int32_t e = middle(s->e, 7);
    s->n = 0;
    if (e > 45000 || e < -45000) {
        s->lag_us += e;
        s->lag_us = s->lag_us < 0 ? 0 : s->lag_us > 400000 ? 400000 : s->lag_us;
        o->seek_set = 1; o->seek = s->cue - frames(left - s->lag_us, s->tempo);
        s->quiet_us = l->us + 40000;
    } else if (e > 600 || e < -600) { s->shift_us = e; s->gentle = 0; }
}
/* In microseconds, how far deck C is behind the beat of the room; 0 = read */
static int behind(const struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, int64_t *us)
{
    int64_t c; uint32_t bar;
    if (!l->room || !l->room_bpm || !l->moves || bm_grid_at(g, l->pos, &c, &bar)) return -1;
    *us = us_of(half(l->room_q16 - s->at - (c - s->cue_q16) * 2 / s->k2, ONE), l->room_bpm);
    return 0;
}
/* The other deck's slider was moved: the same way here. What is lost until it is heard, the correction makes up */
static void follow(struct dc_sync *s, const struct dc_look *l, int64_t dt, struct dc_do *o)
{
    int32_t t; int k2;
    if (s->st == DC_S_FREE || !l->room || !l->room_bpm || l->room_bpm == s->room_bpm) return;
    s->room_bpm = l->room_bpm;
    if (dc_sync_match(l->room_bpm, (uint32_t)s->bpm, &t, &k2) || k2 != s->k2) {                /* too far: it goes on with the tempo it has */
        struct dc_look gone = *l; gone.room = 0;
        if (s->st == DC_S_COMING) coming(s, &gone, dt, o);
        s->st = DC_S_FREE;
    } else if (s->tempo != s->goal) s->goal = t;                 /* still on its way */
    else if (t != s->tempo) { s->tempo = s->goal = t; o->tempo_set = 1; o->tempo = t; }
}
static void slide(struct dc_sync *s, const struct dc_look *l, int64_t dt, struct dc_do *o)       /* to the tempo of another MASTER */
{
    int32_t by = (int32_t)(SOFT_RATE * dt / 1000000), way = s->goal - s->tempo;
    if (by < 1) by = 1;
    s->tempo += way > by ? by : way < -by ? -by : way;
    o->tempo_set = 1; o->tempo = s->tempo; s->quiet_us = l->us + RING_US;
}
/* Where the nearest beat is, once, and there */
static void align(struct dc_sync *s, const struct dc_look *l, int64_t e, struct dc_do *o)
{
    int64_t beat = us_of(ONE, l->room_bpm);
    s->e[s->n++] = (int32_t)e;
    if (s->n < 7) return;
    e = middle(s->e, 7);
    if (s->step == 2 && l->us < s->step_us && (e - s->step_e) * 2 < (s->step_e < 0 ? -s->step_e : s->step_e) && (s->step_e - e) * 2 < (s->step_e < 0 ? -s->step_e : s->step_e)) { s->n = 0; return; }          /* the step is not heard yet */
    if (s->fresh && e < 100000 && e > -100000) s->jump_us += (int32_t)e / 2;     /* so much longer, or shorter, was the way to its first sound: for the next start */
    s->fresh = 0;
    if (s->k2 == 4 && (e > beat / 4 || e < -beat / 4)) { s->cue_q16 = s->cue_q16 ? 0 : ONE; e = half(e + beat / 2, beat); }         /* two of its beats to one: either will do */
    if (s->step == 1 && (e > STEP_FROM || e < -STEP_FROM)) {       /* there, and then once more: what is left */
        s->step = 2; s->step_e = e; s->step_us = l->us + STEP_WAIT; s->quiet_us = l->us + 60000; s->n = 0;
        o->slip_set = 1; o->slip = frames(e, s->tempo);
        return;
    }
    s->step = 0; s->n = 0; s->sum = 0; s->align = 0; s->shift_us = e; s->gentle = s->soft ? 2 : 0;
}
void dc_sync_step(struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, struct dc_do *o)
{
    int64_t dt = l->us - s->was_us, e;
    memset(o, 0, sizeof *o);
    s->was_us = l->us;
    if (s->st == DC_S_OFF || dt <= 0) return;
    if (dt > 200000) dt = 200000;
    follow(s, l, dt, o);
    bend(s, l, dt, o);
    if (s->st == DC_S_COMING) { coming(s, l, dt, o); return; }
    if (s->st == DC_S_LOCKED && !l->room) { s->st = DC_S_FREE; s->goal = s->tempo; return; }
    if (s->tempo != s->goal) { slide(s, l, dt, o); return; }
    if (s->st != DC_S_LOCKED) return;
    if (s->align) { if (s->bend || l->us < s->quiet_us || behind(s, l, g, &e)) s->n = 0; else align(s, l, e, o); return; }
    if (s->bend || s->shift_us || l->us < s->quiet_us || behind(s, l, g, &e)) { s->n = 0; s->sum = 0; return; }
    e = half(e + s->kept_us, us_of(ONE, l->room_bpm));
    if (s->n && (e - s->sum / s->n > 30000 || e - s->sum / s->n < -30000)) { s->n = 0; s->sum = 0; }        /* it jumped */
    s->sum += e; s->n++;
    if (s->n < 50) return;
    e = s->sum / s->n; s->n = 0; s->sum = 0;
    if (e > 60000 || e < -60000) s->kept_us -= e;                /* the other deck was moved off its beat: that is the hand's, the tempo is still ours */
    else if (e > 1500 || e < -1500) { s->shift_us = e; s->gentle = 1; }
}
int dc_sync_beats(const struct dc_sync *s, const struct dc_look *l)
{
    int64_t b = s->st == DC_S_COMING ? (s->at - l->room_q16 + ONE - 1) / ONE : 0;
    return b < 0 ? 0 : b > 9 ? 9 : (int)b;
}
int dc_sync_time(const struct dc_sync *s, const struct dc_look *l, struct bm_grid *g) { int ms, beats; return dc_sync_beside(s, l, g, &ms, &beats); }
int dc_sync_beside(const struct dc_sync *s, const struct dc_look *l, struct bm_grid *g, int *ms, int *beats)
{
    *ms = *beats = 0;
    int64_t c; uint32_t bar;
    if (!l->room || !l->room_bpm || !l->moves || !s->bpm || bm_grid_at(g, l->pos, &c, &bar)) return DC_T_NONE;
    int64_t mine = (int64_t)s->bpm * (100000 + s->tempo) / 100000 * 2, its = (int64_t)l->room_bpm * s->k2, slow = mine > its ? mine - its : its - mine;
    if (slow * 1000 > 5 * its) return DC_T_TEMPO;
    int bars = s->k2 == 2 && bar && l->room_bar;
    int64_t off = bars ? half(in_bar(c, bar) - in_bar(l->room_q16, l->room_bar), BAR) : half(mod(c, ONE) * 2 / s->k2 - mod(l->room_q16, ONE), s->k2 == 4 ? ONE / 2 : ONE);
    int64_t beat = half(off, ONE); *ms = (int)(us_of(beat, l->room_bpm) / 1000); *beats = (int)((off - beat) / ONE);
    int64_t a = off < 0 ? -off : off, b = beat < 0 ? -beat : beat;
    return a < NEAR ? DC_T_IN : b < NEAR ? DC_T_BEAT : beat > 0 ? DC_T_AHEAD : DC_T_BEHIND;
}
