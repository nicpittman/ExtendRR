/* dt_log.c -- ExtendRR, deck test: what it writes into the log. See dt_log.h. No song names: the log may be shown to others.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "dt_log.h"

const char *const DT_WORD[5] = { "", "YES", "ONLY JUST", "NO", "NOT KNOWN" };

void dt_log_limits(void)
{
    char y[24], n[24];
    for (int r = 0; r < DT_RULES; r++) {
        const struct dt_limit *l = &DT_LIMIT[r];
        dt_number(y, sizeof y, r, l->yes); dt_number(n, sizeof n, r, l->no);
        int never = l->no == DT_NEVER_UP || l->no == DT_NEVER_DOWN;
        xrr_log("DECKTEST rule %d, %s: YES %s %s, %s%s%s", r + 1, l->name, l->less ? "from" : "up to", y, never ? "never a NO" : l->less ? "NO up to " : "NO from ", never ? "" : n, l->need ? ", has to be known" : "");
    }
}
void dt_log_part(const struct dt_part *p, const struct dt_measured *m, const char *extra)
{
    char a[2][24], b[24], why[96]; unsigned n = m->calls ? m->calls : 1;
    dt_why(why, sizeof why, p);
    xrr_log("DECKTEST_PART %d DECKS, %s: %s. %s [%u.%u s%s%s]", p->decks, DT_CASE_NAME[p->what], DT_WORD[p->a.word], why, (unsigned)m->ms / 1000, (unsigned)m->ms / 100 % 10, extra[0] ? "; " : "", extra);
    for (int r = 0; r < DT_RULES; r += 2) {              /* every number beside its limits, two on a line */
        char t[2][120];
        for (int k = 0; k < 2; k++) {
            t[k][0] = 0;
            if (r + k >= DT_RULES) continue;
            const struct dt_limit *l = &DT_LIMIT[r + k];
            dt_number(a[0], sizeof a[0], r + k, p->v[r + k]); dt_number(a[1], sizeof a[1], r + k, l->yes); dt_number(b, sizeof b, r + k, l->no);
            if (l->no == DT_NEVER_UP || l->no == DT_NEVER_DOWN) snprintf(b, sizeof b, "never");
            snprintf(t[k], sizeof t[k], "%s%s %s (YES %s, NO %s) %s", k ? " | " : "", l->name, a[0], a[1], b, DT_WORD[dt_word_of(r + k, p->v[r + k])]);
        }
        xrr_log("DECKTEST   %s%s", t[0], t[1]);
    }
    xrr_log("DECKTEST   audio thread: %u blocks, over 2.0/2.4/2.9/5.8 ms %u/%u/%u/%u, its own work %u us a block, longest %u; extra decks in it %u.%u us, longest %u; %u blocks made, checksum %08x; sent away %d times",
            (unsigned)m->calls, (unsigned)m->gaps[0], (unsigned)m->gaps[1], (unsigned)m->gaps[2], (unsigned)m->gaps[3], (unsigned)m->work_us / n, (unsigned)m->work_most, (unsigned)m->mine_us / n, (unsigned)(m->mine_us * 10ull / n % 10), (unsigned)m->mine_most, (unsigned)m->made, (unsigned)m->sum, m->trips);
    if (m->seconds) xrr_log("DECKTEST   free: processor 1 %d %% (fullest second %d %%, %d of %d seconds under 5 %%, %d in a row under 1 %%), processor 2 %d %% (%d %%, %d of %d, %d); what only takes idle time counts as free, else %d %% and %d %%; fullest second while loading %d %% and %d %%",
            (int)m->idle[0], (int)m->least[0], (int)m->full[0], (int)m->seconds, (int)m->row[0], (int)m->idle[1], (int)m->least[1], (int)m->full[1], (int)m->seconds, (int)m->row[1], (int)m->bare[0], (int)m->bare[1], (int)m->loading[0], (int)m->loading[1]);
    for (int x = 0; x < p->decks - 2 && x < 2; x++) {
        const struct dt_extra *e = &m->x[x]; unsigned ms = e->read_ms ? e->read_ms : 1;
        xrr_log("DECKTEST   deck %d, %s: ready after %u ms, of them %u for its turn at the stick; %u.%u MB in %u ms = %u.%u MB/s, slowest 64 KB %u ms", x + 3, e->format[0] ? e->format : "nothing", (unsigned)e->ready_ms, (unsigned)e->wait_ms,
                (unsigned)(e->bytes >> 20), (unsigned)((e->bytes >> 10) % 1024 * 10 / 1024), (unsigned)e->read_ms, (unsigned)(e->bytes / ms / 1000), (unsigned)(e->bytes / ms / 100 % 10), (unsigned)e->worst_ms);
    }
    if (p->decks > 2 && m->costs) xrr_log("DECKTEST   extra decks, dearest second in thousandths of processor 2: %d (reading %d, decoding %d, working ahead %d, Master Tempo %d, audio thread %d)", (int)m->costs, (int)m->cost[0], (int)m->cost[1], (int)m->cost[2], (int)m->cost[3], (int)m->cost[4]);
    if (p->decks > 2) xrr_log("DECKTEST   working ahead: stood %u.%u ms at most (own work %u.%u, the song's line %u.%u, had by %s, woke %u.%u late); Master Tempo began anew by itself: deck 3 %u times, deck 4 %u; late: deck 3 %u, deck 4 %u, from %u to %u ms after they played",
            (unsigned)m->stood / 1000, (unsigned)m->stood / 100 % 10, (unsigned)m->own / 1000, (unsigned)m->own / 100 % 10, (unsigned)m->line / 1000, (unsigned)m->line / 100 % 10, m->by ? m->by : "nobody", (unsigned)m->woke / 1000, (unsigned)m->woke / 100 % 10,
            (unsigned)m->anew[0], (unsigned)m->anew[1], (unsigned)m->late_of[0], (unsigned)m->late_of[1], (unsigned)m->late_at[0], (unsigned)m->late_at[1]);
    char t[900] = ""; size_t at;
    for (int i = 0; i < m->workers; i++) {
        const struct dt_worker *w = &m->w[i]; char q[3][40] = { "", "", "" };
        const int32_t v[3] = { w->ran, w->queued, w->stick }; static const char *const SAY[3] = { " ran %d.%d %%", ", waited for it %d.%d %%", ", for the stick %d.%d %%" };
        for (int k = 0; k < 3; k++) if (v[k] >= 0) snprintf(q[k], sizeof q[k], SAY[k], (int)v[k] / 10, (int)v[k] % 10);         /* what this player does not say is left out */
        if ((at = strlen(t)) + 90 < sizeof t) snprintf(t + at, sizeof t - at, "%s%s on processor %d%s%s%s", at ? "; " : "", w->name, w->core + 1, q[0], q[1], q[2]);
    }
    if (t[0]) xrr_log("DECKTEST   threads: %s", t);
}
void dt_log_results(const struct dt_plan *q)
{
    char w[96];
    for (int n = 2; n <= 4; n++) {
        const struct dt_part *by; int r = dt_result(q, n, &by);
        if (r == DT_NONE || !by) continue;
        dt_why(w, sizeof w, by);
        xrr_log("DECKTEST_RESULT %d DECKS%s: %s. %s%s%s", n, by->what == DT_LONG ? ", LONG" : "", DT_WORD[r], w, r == DT_YES ? "" : ", in: ", r == DT_YES ? "" : DT_CASE_NAME[by->what]);
    }
}
void dt_log_controls(const struct dt_controls *c, const int32_t raw[DT_CONTROLS][2])
{
    char t[64];
    for (int i = 0; i < DT_CONTROLS; i++) {
        const struct dt_move *m = &c->m[i];
        dt_control_says(t, sizeof t, c, i);
        xrr_log("DECKTEST_CONTROL %s (0x%04x): %s; %u events, %u not a number, %d to %d, at rest %d to %d in %u events; in the sound engine %d to %d; the player's own number before %d, after %d", DT_CONTROL[i].name, DT_CONTROL[i].key, t,
                (unsigned)m->events, (unsigned)m->odd, (int)m->least, (int)m->most, (int)m->still_least, (int)m->still_most, (unsigned)m->still_events, (int)m->engine_least, (int)m->engine_most, (int)raw[i][0], (int)raw[i][1]);
    }
}
