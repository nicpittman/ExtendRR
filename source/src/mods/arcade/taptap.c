/* taptap.c -- ExtendRR: RR Arcade, TAPRR: a song of your own, four pads.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Notes come down four lanes, one for each pad, and are due when the song is there. What counts is where the song was when
 * the pad went down, not when a picture showed it. Two players have the same notes and nothing else in common. The game
 * lasts about two and a half minutes and ends with a part of the song; "whole song" plays it to the end.
 */
#include "arc_small.h"
#include <string.h>
#include "taptap.h"

#define SMP(ms) ((int32_t)((int64_t)(ms) * 441 / 10))
static int32_t place(uint32_t smp) { int32_t v = (int32_t)smp, end = 1 << 29; return v > end ? end : v < -end ? -end : v; }      /* in the song, in samples; nothing beyond three hours, so that differences fit */
#define LONG_MS 150000                    /* then the game ends with the next part of 16 bars */
#define FIRST_MS 2500                     /* nothing is due before that */
#define END_MS 18000                      /* no note in the last seconds: the frame stops the game 15 s before the song ends */
static const int16_t PERFECT[ARC_LEVELS] = TAP_PERFECT, GOOD[ARC_LEVELS] = TAP_GOOD;
int16_t tap_timing, tap_learnt;
const uint32_t tap_lane[4] = { 0xff4060, 0xffbe28, 0x28f096, 0x3c96ff };

int tap_heat(int streak) { int h = 0; for (int at = 16; h < 5 && streak >= at; at *= 2) h++; return h; }
int tap_accuracy(const struct tap_side *s) { int n = 2 * (s->perfect + s->good + s->missed) + s->stray + s->dropped; return n ? (s->perfect * 2000 + s->good * 1000) / n : 0; }      /* a stray press is half a miss, and so is a long one let go too soon */

static void start(void *g, int players, int level, uint32_t seed)
{
    struct taptap *t = g;
    t->players = players; t->level = level & 15; t->whole = (level & ARC_OPTION) != 0; t->rnd = seed;
    if (t->level >= ARC_LEVELS) t->level = ARC_NORMAL;
    for (int p = 0; p < 2; p++) {
        struct tap_side *s = &t->side[p];
        s->hold = s->gone = -1; s->word_ms = s->time_ms = 65535; s->learnt = tap_learnt;
        for (int l = 0; l < 4; l++) s->lane_ms[l] = s->press_ms[l] = 65535;
    }
}
static void begin(struct taptap *t, const struct arc_music *m)       /* the song is there: its notes, and which of them are this game */
{
    uint32_t from = m->pos_smp + (uint32_t)SMP(FIRST_MS), end = m->band_count * 294u, stop = 0;
    t->count = (uint32_t)tap_notes_make(t->note, TAP_NOTES, m, t->level); t->started = 1; t->was = (uint32_t)place(m->pos_smp);
    end = end > (uint32_t)SMP(END_MS) ? end - (uint32_t)SMP(END_MS) : 0;
    for (uint32_t i = 0; i < t->count; i++) {
        const struct tap_note *q = &t->note[i];
        if (!t->whole && !stop && q->flag & TAP_PART && q->smp > from + (uint32_t)SMP(LONG_MS)) stop = q->smp;
        if (q->smp >= from && q->smp + (uint32_t)SMP(q->hold_ms) < end && (!stop || q->smp < stop)) t->last = i + 1;
        else for (int p = 0; p < 2; p++) t->side[p].did[i] = TAP_SKIPPED;
    }
}
static void say(struct tap_side *s, int w) { s->word = (uint8_t)w; s->word_ms = 0; }

static int32_t far(int32_t v) { return v < 0 ? -v : v; }
/* How these hands are. Every note that is over looks for the press nearest to it, hit or not; one that has another near it in its lane does not
 * teach, for nobody knows whose press that was. The middle one of the last nine is it: from the fifth on, if half of them lie close together, and
 * if these hands are playing: most notes had a press, and most presses a note. Whoever drums about has the one or the other, hardly ever both.
 * Several pads at once where one is due teach nothing */
static void learn(const struct taptap *t, struct tap_side *s, int32_t now)
{
    for (; s->taught < t->last && now - (int32_t)t->note[s->taught].smp > SMP(320); s->taught++) {
        const struct tap_note *q = &t->note[s->taught]; int32_t best = SMP(260), v[TAP_SAMPLES], when = 0; int known = 0, alone = 1, with = 0;
        if (s->did[s->taught] == TAP_SKIPPED) continue;
        for (uint32_t i = s->taught; alone && i > 0 && q->smp - t->note[i - 1].smp < (uint32_t)SMP(450); i--) alone = t->note[i - 1].lane != q->lane;
        for (uint32_t i = s->taught + 1; alone && i < t->last && t->note[i].smp - q->smp < (uint32_t)SMP(450); i++) alone = t->note[i].lane != q->lane;
        for (uint32_t i = 0; i < TAP_PRESSES && i < s->presses; i++) {
            int32_t d = s->press[i].at - (int32_t)q->smp;
            if (s->press[i].lane == q->lane && far(d) < far(best)) { best = d; known = 1; when = s->press[i].at; }
        }
        for (uint32_t i = 0; known && i < TAP_PRESSES && i < s->presses; i++) with += far(s->press[i].at - when) < SMP(40);
        if (with > (q->flag & TAP_PAIR ? 2 : 1)) continue;
        s->met += (uint32_t)known;
        if (!known || !alone) continue;
        s->sample[s->samples++ % TAP_SAMPLES] = (struct tap_sample){ best * 10 / 441, s->presses, s->taught, s->met };
        int n = s->samples < TAP_SAMPLES ? (int)s->samples : TAP_SAMPLES; const struct tap_sample *o = &s->sample[s->samples < TAP_SAMPLES ? 0 : s->samples % TAP_SAMPLES];
        uint32_t notes = s->taught - o->notes, presses = s->presses - o->presses, met = s->met - o->met;
        if (n < 5 || presses * 2 > met * 3 + 5 || met * 4 < notes * 3) continue;
        for (int i = 0; i < n; i++) { int k = i; for (; k > 0 && v[k - 1] > s->sample[i].ms; k--) v[k] = v[k - 1]; v[k] = s->sample[i].ms; }
        int mid = v[n / 2], by = mid - s->learnt;
        if (v[3 * n / 4] - v[n / 4] <= 90 && (by > 12 || by < -12)) s->learnt = (int16_t)(mid > TAP_LEARN_MAX ? TAP_LEARN_MAX : mid < -TAP_LEARN_MAX ? -TAP_LEARN_MAX : mid);
        if (s == t->side) tap_learnt = s->learnt;
    }
}
/* how far a press lies outside of what is right: 0 from the note to where these hands mostly are */
static int32_t outside(const struct tap_side *s, int32_t d) { int32_t to = SMP(s->learnt), lo = to < 0 ? to : 0, hi = to > 0 ? to : 0; return d < lo ? d - lo : d > hi ? d - hi : 0; }
static void press(struct taptap *t, struct tap_side *s, int lane, int32_t at)
{
    int best = -1; int32_t good = SMP(GOOD[t->level] + (s->samples < 5 ? 50 : 0)), reach = good + far(SMP(s->learnt)), mid = SMP(s->learnt) / 2;      /* the first few count from further off: what these hands do is not known yet */
    s->press[s->presses % TAP_PRESSES].at = at; s->press[s->presses++ % TAP_PRESSES].lane = (uint8_t)lane;
    s->press_ms[lane] = 0;
    for (uint32_t i = s->next; i < t->last && (int32_t)t->note[i].smp - at <= reach; i++) {      /* the closest one in this lane */
        int32_t d = at - (int32_t)t->note[i].smp;
        if (s->did[i] || t->note[i].lane != lane || far(outside(s, d)) > good) continue;
        if (best < 0 || far(d - mid) < far(at - (int32_t)t->note[best].smp - mid)) best = (int)i;
    }
    if (best < 0) {                                            /* nothing there. With notes about that costs something: else all pads all the time would be the way to play. In a rest anybody may drum */
        for (uint32_t i = s->next; i < t->last && (int32_t)t->note[i].smp - at <= SMP(700); i++) if (!s->did[i]) { s->streak = 0; s->stray++; s->score = s->score > 15 ? s->score - 15 : 0; break; }
        return;
    }
    int32_t d = at - (int32_t)t->note[best].smp, off = outside(s, d); int perfect = far(off) <= SMP(PERFECT[t->level]);
    s->did[best] = perfect ? TAP_HIT_PERFECT : TAP_HIT_GOOD;
    if (perfect) s->perfect++; else s->good++;
    if (++s->streak > s->best) s->best = s->streak;
    s->score += (perfect ? 100 : 50) + (s->streak < 50 ? s->streak : 50);      /* mostly how exact; the streak helps, and stops growing */
    s->late_sum += d * 10 / 441; s->late_n++;
    s->lane_ms[lane] = 0; s->lane_how[lane] = s->did[best]; say(s, perfect ? TAP_HIT_PERFECT : off < 0 ? TAP_EARLY : TAP_LATE);
    if (t->note[best].hold_ms) { s->hold = best; s->hold_paid = 0; s->gone = -1; s->longs++; }
}
static void play(struct taptap *t, int p, const struct arc_input *in, int32_t now)
{
    struct tap_side *s = &t->side[p]; int32_t fix = SMP(tap_timing);
    for (int l = 0; l < 4; l++) {
        if (s->lane_ms[l] < 60000) s->lane_ms[l] += ARC_STEP_MS;
        if (s->press_ms[l] < 60000) s->press_ms[l] += ARC_STEP_MS;
    }
    if (s->word_ms < 60000) s->word_ms += ARC_STEP_MS;
    if (s->time_ms < 60000) s->time_ms += ARC_STEP_MS;
    for (int l = 0; l < 4; l++) if (in->down & ARC_PAD1 << l) press(t, s, l, place((uint32_t)in->at_smp[l + 2]) - fix);
    /* what nobody hit in time is missed. A press can be a few steps older than now, so not at once */
    for (uint32_t i = s->next; i < t->last && now - fix - (int32_t)t->note[i].smp > SMP(GOOD[t->level] + 40 + (s->learnt > 0 ? s->learnt : 0)); i++) if (!s->did[i]) { s->did[i] = TAP_MISSED; s->missed++; s->streak = 0; say(s, TAP_MISSED); }
    while (s->next < t->last && s->did[s->next]) s->next++;
    s->held = in->held; learn(t, s, now - fix);
    if (s->hold >= 0) {                                        /* a long one: paid while it is held, four times a second. Its end is as wide as a hit, and hands that come early let go early */
        const struct tap_note *q = &t->note[s->hold]; int in_ms = (now - fix - (int32_t)q->smp) / 44, down = s->held & ARC_PAD1 << q->lane;
        while (s->hold_paid < in_ms / 250 && s->hold_paid < q->hold_ms / 250) { s->hold_paid++; s->score += 20; }
        if (in_ms >= q->hold_ms || (!down && in_ms - (s->learnt < 0 ? s->learnt : 0) >= q->hold_ms - GOOD[t->level])) { s->score += 50; s->hold = -1; s->lane_ms[q->lane] = 0; s->lane_how[q->lane] = TAP_HIT_PERFECT; say(s, TAP_HELD); }
        else if (!down) { s->gone = s->hold; s->hold = -1; s->streak = 0; s->dropped++; say(s, TAP_LET_GO); }
    }
    float h = (float)tap_heat(s->streak);
    s->heat = h > s->heat ? arc_clamp(s->heat + 0.02f, 0, h) : arc_clamp(s->heat - 0.05f, h, 5);
}
static int step(void *g, const struct arc_input in[2], const struct arc_music *m)
{
    struct taptap *t = g;
    t->ms += ARC_STEP_MS;
    if (!m->real) return (t->silent_ms += ARC_STEP_MS) > 3000 ? ARC_OVER : ARC_RUNS;       /* no song, no game */
    t->silent_ms = 0;
    if (!t->started) begin(t, m);
    int32_t now = place(m->pos_smp), went = now - (int32_t)t->was; t->was = (uint32_t)now;
    if (went > SMP(400)) for (int p = 0; p < 2; p++) {         /* the song jumped, or the game was paused: what lies between was nobody's fault */
        struct tap_side *s = &t->side[p]; s->hold = s->gone = -1;
        for (uint32_t i = s->next; i < t->last && (int32_t)t->note[i].smp < now + SMP(600); i++) if (!s->did[i]) s->did[i] = TAP_SKIPPED;
    }
    if (in[0].knob) {                                          /* TIMING, for pads and picture alike: a click is 5 ms */
        int v = tap_timing + 5 * in[0].knob; tap_timing = (int16_t)(v > TAP_TIMING_MAX ? TAP_TIMING_MAX : v < -TAP_TIMING_MAX ? -TAP_TIMING_MAX : v); t->side[0].time_ms = t->side[1].time_ms = 0;
    }
    for (int p = 0; p < t->players; p++) play(t, p, &in[p], now);
    return !t->last || now > (int32_t)t->note[t->last - 1].smp + SMP(t->note[t->last - 1].hold_ms + 1500) ? ARC_OVER : ARC_RUNS;
}
void tap_tell(const void *g, struct tap_tells *o)
{
    const struct taptap *t = g; const struct tap_side *s = &t->side[0];
    *o = (struct tap_tells){ s->late_n, s->late_n ? (int)(s->late_sum / s->late_n) : 0, s->perfect, s->missed, s->stray, s->longs, s->dropped, t->level };
}
static void result(const void *g, struct arc_result *r)
{
    static const struct { int from; const char *line; } SAY[] = {
        { 985, "The booth is yours." }, { 930, "Tight. Almost suspicious." }, { 850, "Nobody on the floor noticed the rest." },
        { 700, "Good hands. Now introduce them to your ears." }, { 500, "There is a SYNC button, you know." }, { 200, "The pads are the square ones." }, { 0, "Bold of you to just listen." } };
    const struct taptap *t = g; const struct tap_side *a = &t->side[0], *b = &t->side[1]; int top = tap_accuracy(a), i = 0;
    r->score[0] = a->score; r->score[1] = b->score; r->winner = -1;
    if (t->players == 2) { r->winner = a->score > b->score ? 0 : b->score > a->score ? 1 : -1; if (r->winner == 1) top = tap_accuracy(b); }
    while (top < SAY[i].from) i++;
    r->line = !t->last ? "No notes in this one. Try a song with a beat." : t->players == 2 && a->score == b->score ? "A draw. Nobody will believe it." : SAY[i].line;
    r->stars = (uint8_t)(top >= 970 ? 5 : top >= 900 ? 4 : top >= 750 ? 3 : top >= 500 ? 2 : 1);
}
const struct arc_game arc_taptap = {
    .id = "taptap", .name = "TAPRR", .how = "Your song. Four pads. No excuses.", .state_bytes = sizeof(struct taptap), .full = 1,
    .start = start, .step = step, .draw = taptap_draw, .result = result,
    .says = { "One at a time, a few to hold", "The tune, two at once, long notes", "Runs, long notes, no mercy" },
    .keys = "PADS hit, hold the long ones   Turn BROWSE if it sounds late or early", .option = "whole song", .level2 = 1, .song = ARC_SONG_MUST, .summary = taptap_summary, .keep_song = 1, .pad_light = tap_lane, .cover = taptap_cover, .tint = 0x28f096,
};
_Static_assert(sizeof(struct taptap) <= ARC_STATE_MAX, "TAPRR is too big");
