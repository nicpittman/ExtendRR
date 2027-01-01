/* dt_rules.c -- ExtendRR, deck test: the numbers it passes or fails by. See dt_rules.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * THE NUMBERS ARE FIXED BEFORE A RUN. Whoever changes one after a result says so in the log line of the next run (they are printed
 * there) and runs it again; a result is never judged a second time by other numbers.
 *
 * A NO needs harm, or the edge of it: a gap or half a millisecond before one more than once, decks 1 and 2 running dry, deck 3 with
 * holes. Waiting and a full processor alone only make an ONLY JUST, except a processor that is full for most of the time.
 */
#include <stdio.h>
#include <string.h>
#include "dt_rules.h"

const struct dt_limit DT_LIMIT[DT_RULES] = {
    [DT_R_GAP]    = { "longest time between two blocks", "us", "a gap in the sound", 2400, 2901, 0, 1, 1 },
    [DT_R_CLOSE]  = { "blocks close to a gap (over 2.40 ms)", "", "the sound came close to a gap", 0, 2, 0, 1, 1 },
    [DT_R_REAL1]  = { "deck 1, least decoded", "ms", "deck 1 had little sound ready", 8000, 3999, 1, 1, 1 },
    [DT_R_REAL2]  = { "deck 2, least decoded", "ms", "deck 2 had little sound ready", 8000, 3999, 1, 1, 1 },
    [DT_R_TEMPO1] = { "deck 1, Master Tempo ahead", "frames", "Master Tempo of deck 1 was nearly late", 512, 127, 1, 0, 1 },
    [DT_R_TEMPO2] = { "deck 2, Master Tempo ahead", "frames", "Master Tempo of deck 2 was nearly late", 512, 127, 1, 0, 1 },
    [DT_R_LATE]   = { "extra decks, blocks too late", "", "the extra deck had gaps in its sound", 0, 21, 0, 0, 0 },
    [DT_R_EXTRA3] = { "deck 3, least decoded", "ms", "deck 3 had little sound ready", 3000, 999, 1, 0, 0 },
    [DT_R_EXTRA4] = { "deck 4, least decoded", "ms", "deck 4 had little sound ready", 3000, 999, 1, 0, 0 },
    [DT_R_RING]   = { "extra decks, fewest blocks ready", "", "the extra deck was nearly late", 24, DT_NEVER_DOWN, 1, 0, 0 },
    [DT_R_READY]  = { "extra decks, from LOAD to ready", "ms", "the extra deck took long to load", 8000, 30001, 0, 0, 0 },
    [DT_R_STICK]  = { "slowest 64 KB from the stick", "ms", "the stick was slow", 500, 3001, 0, 0, 0 },
    [DT_R_TURN]   = { "waited for its turn at the stick", "/1000", "the extra deck waited long for the stick", 300, DT_NEVER_UP, 0, 0, 0 },
    [DT_R_QUEUE]  = { "waited for the processor", "/1000", "the extra deck waited long for the processor", 300, DT_NEVER_UP, 0, 0, 0 },
    [DT_R_CPU0]   = { "processor 1, seconds nearly full", "%", "processor 1 was nearly full", 10, 51, 0, 0, 2 },
    [DT_R_CPU1]   = { "processor 2, seconds nearly full", "%", "processor 2 was nearly full", 10, 51, 0, 0, 2 },
    [DT_R_MEMORY] = { "memory left", "MB", "little memory is left", 80, 39, 1, 0, 0 },
};

int dt_word_of(int r, int32_t v)
{
    const struct dt_limit *l = &DT_LIMIT[r];
    if (v == DT_NA) return DT_NONE;
    if (l->less) return v <= l->no ? DT_NO : v < l->yes ? DT_JUST : DT_YES;
    return v >= l->no ? DT_NO : v > l->yes ? DT_JUST : DT_YES;
}
struct dt_answer dt_judge(const int32_t v[DT_RULES], const int32_t *alone)
{
    struct dt_answer no = { DT_NONE, DT_RULES, 0 }, open = no, just = no;
    for (int r = 0; r < DT_RULES; r++) {
        const struct dt_limit *l = &DT_LIMIT[r]; int w = dt_word_of(r, v[r]);
        if (w == DT_NONE) { if (l->need && !open.word) open = (struct dt_answer){ DT_OPEN, (uint8_t)r, 0 }; continue; }
        if (w == DT_YES) continue;
        if (alone && l->base) {                  /* no better without an extra deck: then it is not the extra deck's doing */
            int b = dt_word_of(r, alone[r]);
            if (b != DT_NONE && b >= w) { if (l->base == 1 && !open.word) open = (struct dt_answer){ DT_OPEN, (uint8_t)r, 1 }; continue; }
        }
        if (w == DT_NO) { if (!no.word) no = (struct dt_answer){ DT_NO, (uint8_t)r, 0 }; }
        else if (!just.word) just = (struct dt_answer){ DT_JUST, (uint8_t)r, 0 };
    }
    return no.word ? no : open.word ? open : just.word ? just : (struct dt_answer){ DT_YES, DT_RULES, 0 };
}
int dt_wants_alone(const int32_t v[DT_RULES])
{
    for (int r = 0; r < DT_RULES; r++) { int w = dt_word_of(r, v[r]); if (DT_LIMIT[r].base && (w == DT_JUST || w == DT_NO)) return 1; }
    return 0;
}
void dt_none(int32_t v[DT_RULES]) { for (int r = 0; r < DT_RULES; r++) v[r] = DT_NA; }
void dt_worse(int32_t v[DT_RULES], const int32_t m[DT_RULES])
{
    for (int r = 0; r < DT_RULES; r++) {
        if (m[r] == DT_NA) continue;
        if (v[r] == DT_NA || (DT_LIMIT[r].less ? m[r] < v[r] : m[r] > v[r])) v[r] = m[r];
    }
}
int dt_total(const struct dt_answer *a, int n, int *which)
{
    static const uint8_t ORDER[] = { DT_NO, DT_OPEN, DT_JUST, DT_YES };
    for (unsigned o = 0; o < sizeof ORDER; o++) for (int i = 0; i < n; i++) if (a[i].word == ORDER[o]) { if (which) *which = i; return ORDER[o]; }
    if (which) *which = -1;
    return DT_NONE;
}
void dt_number(char *o, unsigned cap, int r, int32_t v)
{
    const char *u = DT_LIMIT[r].unit;
    if (v == DT_NA) snprintf(o, cap, "?");
    else if (!strcmp(u, "us")) snprintf(o, cap, "%d.%02d ms", (int)(v / 1000), (int)(v / 10 % 100));
    else if (r == DT_R_REAL1 || r == DT_R_REAL2 || r == DT_R_EXTRA3 || r == DT_R_EXTRA4 || r == DT_R_READY) snprintf(o, cap, "%d.%d s", (int)(v / 1000), (int)(v / 100 % 10));
    else if (r == DT_R_RING) snprintf(o, cap, "%d of 96", (int)v);
    else if (!strcmp(u, "/1000")) snprintf(o, cap, "%d.%d %%", (int)(v / 10), (int)(v % 10));
    else snprintf(o, cap, "%d%s%s", (int)v, u[0] ? " " : "", u);
}

int dt_counts(struct dt_deck *d, const struct dt_song *s, int32_t full, long now)
{
    long went = d->seen ? now - d->seen : 0;
    int jump = d->last >= 0 && d->seen && s->ahead_ms >= 0 && d->last - s->ahead_ms > 2 * went + DT_JUMP_MS;
    if (!s->loaded || s->ahead_ms < 0 || s->song != d->song || !d->seen || jump) { d->song = s->song; d->since = now; d->armed = 0; d->runs = 0; }
    d->seen = now; d->last = s->loaded ? s->ahead_ms : -1;
    if (!s->playing) d->runs = 0; else if (!d->runs) d->runs = now;
    if (!s->loaded || s->ahead_ms < 0) return 0;
    if (s->ahead_ms >= full || now - d->since >= DT_ARM_MS) d->armed = 1;
    if (!s->playing) return 0;
    return (d->armed && !s->at_end && (s->left_ms < 0 || (int64_t)s->ahead_ms + DT_END_MS < s->left_ms) ? DT_C_AHEAD : 0)
         | (now - d->runs >= DT_STEADY_MS && (s->left_ms < 0 || s->left_ms > DT_END_MS + 2000) ? DT_C_TEMPO : 0);
}
