/* warn_queue.c -- ExtendRR, warnings: what is said now, when several things want to be (no screen, no player, no clock of its own).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One at a time. What nobody has seen yet goes first, the more important before the less; it may only be cut short by something more
 * important, and has its turn after that. Then those that stay take turns. A message whose cause is over before it had its turn
 * is still shown, for WQ_SEEN: the player lets some stand for a second only, and none of them may be lost.
 */
#include <stdio.h>
#include <string.h>
#include "warn_int.h"

void wq_init(struct wq *q) { memset(q, 0, sizeof *q); q->cur = -1; }

/* 0 first: the player's errors, its warnings, our errors, our warnings, then what is good to know */
static int rank(const struct wq_item *p)
{
    if (p->grade == XRR_WARN_INFO) return p->player ? 4 : 5;
    return (p->player ? 0 : 2) + (p->grade == XRR_WARN_ATTENTION);
}
static int seen(const struct wq_item *p) { return p->shown >= WQ_SEEN; }
static int over(const struct wq *q, const struct wq_item *p) { return p->most && p->shown >= p->most && !(q->stay && p->player && p->grade > XRR_WARN_INFO); }
static void end(struct wq *q, struct wq_item *p, long now)       /* its cause is over */
{
    if (seen(p)) { p->used = 0; if (q->cur == (int)(p - q->it)) q->cur = -1; }
    else if (!p->gone) { p->gone = 1; p->off = now; }
}
/* A free place, or that of the least important thing that is seen or older: never one the player still waits with */
static struct wq_item *place(struct wq *q, int r)
{
    struct wq_item *worst = NULL;
    for (int i = 0; i < WQ_N; i++) {
        struct wq_item *p = &q->it[i];
        if (!p->used) return p;
        if (rank(p) < r || (p->player && !p->gone && !seen(p))) continue;
        if (!worst || rank(p) > rank(worst) || (rank(p) == rank(worst) && p->at - worst->at < 0)) worst = p;
    }
    if (worst && q->cur == (int)(worst - q->it)) q->cur = -1;
    return worst;
}
static struct wq_item *fresh(struct wq *q, struct wq_item *p, long now)
{
    memset(p, 0, sizeof *p);
    p->used = 1; p->at = now; p->gen = ++q->gen;
    return p;
}

static struct wq_item *find_player(struct wq *q, int what, int number, int deck)
{
    for (int i = 0; i < WQ_N; i++) { struct wq_item *p = &q->it[i]; if (p->used && p->player && p->what == what && p->number == number && p->deck == deck) return p; }
    return NULL;
}
struct wq_item *wq_player(struct wq *q, long now, const struct warn_text *t, const char *words, int deck)
{
    struct wq_item *p = find_player(q, t->what, t->number, deck);
    struct wq_item is = { .player = 1, .grade = t->grade };
    if (p && !p->gone) return p;
    if (!p) p = place(q, rank(&is));
    if (!p) return NULL;
    fresh(q, p, now);
    p->player = 1; p->grade = t->grade; p->what = t->what; p->number = t->number; p->deck = (int8_t)deck;
    if (!t->stays) p->most = t->grade == XRR_WARN_INFO ? 3000 : 10000;       /* after that it stands at the deck alone */
    snprintf(p->words, sizeof p->words, "%s", words ? words : "");
    warn_text_fill(p->plain, sizeof p->plain, t->plain, deck);
    return p;
}
void wq_player_gone(struct wq *q, long now, int what, int number, int deck)
{
    struct wq_item *p = find_player(q, what, number, deck);
    if (p && !p->gone) end(q, p, now);
}

int wq_say(struct wq *q, long now, const struct xrr_warn *w)
{
    struct wq_item *p = NULL, is = { .grade = (uint8_t)w->grade };
    if (!w->id || !w->words || w->grade < XRR_WARN_INFO || w->grade > XRR_WARN_ERROR) return 0;
    char id[sizeof is.id], words[sizeof is.words], plain[sizeof is.plain];
    int deck = w->deck >= 1 && w->deck <= 4 ? w->deck : 0;
    snprintf(id, sizeof id, "%s", w->id); snprintf(words, sizeof words, "%s", w->words);
    warn_text_fill(plain, sizeof plain, w->plain, deck);
    for (int i = 0; i < WQ_N; i++) if (q->it[i].used && !q->it[i].player && !strcmp(q->it[i].id, id)) p = &q->it[i];
    int same = p && !strcmp(p->words, words) && !strcmp(p->plain, plain) && p->grade == w->grade && p->deck == deck;
    if (!same) {
        if (!p) p = place(q, rank(&is));
        if (!p) return 0;
        if (q->cur == (int)(p - q->it)) q->cur = -1;
        fresh(q, p, now);
        memcpy(p->id, id, sizeof id); memcpy(p->words, words, sizeof words); memcpy(p->plain, plain, sizeof plain);
        p->grade = (uint8_t)w->grade; p->deck = (int8_t)deck;
    }
    p->gone = 0;
    p->most = w->ms > 0 ? w->ms < WQ_SEEN ? WQ_SEEN : w->ms : 0;
    return 1;
}
void wq_done(struct wq *q, long now, const char *id)
{
    for (int i = 0; id && i < WQ_N; i++) if (q->it[i].used && !q->it[i].player && !strncmp(q->it[i].id, id, sizeof q->it[i].id - 1)) end(q, &q->it[i], now);
}
int wq_ours(const struct wq *q) { int n = 0; for (int i = 0; i < WQ_N; i++) n += q->it[i].used && !q->it[i].player; return n; }
static int at_once(const struct wq_item *p)      /* over the song list */
{
    return p->player ? warn_text_now(p->what, p->number) && (p->shown < WQ_LISTED || (p->what == WT_DECK && p->grade < XRR_WARN_ERROR)) : p->grade > XRR_WARN_INFO;
}
static int can(const struct wq *q, int i, int who)
{
    const struct wq_item *p = &q->it[i];
    if (who == WQ_LIST) return p->used && !over(q, p) && at_once(p);
    return p->used && !over(q, p) && (who == WQ_ALL || (who == WQ_OURS && !p->player) || (who == WQ_NEW && p->grade > XRR_WARN_INFO && p->at - q->film >= 0));
}
/* The song list says the rest itself.
 * Under the start animation nothing is read. Only what a deck says for a moment, as NOT LOADED, is over with it: the screen that comes next has it at the deck */
static int read_by_itself(const struct wq_item *p, int who)
{
    if (!p->player) return 0;
    if (who == WQ_LIST) return !warn_text_now(p->what, p->number);
    return who == WQ_NEW ? p->what == WT_DECK && p->grade == XRR_WARN_INFO : who != WQ_ALL;
}
int wq_unread(const struct wq *q) { for (int i = 0; i < WQ_N; i++) { const struct wq_item *p = &q->it[i]; if (p->used && p->player && !p->gone && p->grade > XRR_WARN_INFO && !seen(p)) return 1; } return 0; }
const struct wq_item *wq_pick(struct wq *q, long now, int who, int *at, int *count)
{
    long dt = q->last ? now - q->last : 0;
    int n = 0, best = -1, turn = -1, k = 0, nth = 0;
    q->last = now ? now : 1;
    if (dt < 0 || dt > 1000) dt = dt < 0 ? 0 : 1000;
    if (q->cur >= 0 && q->it[q->cur].used) q->it[q->cur].shown += (int)dt;
    for (int i = 0; i < WQ_N; i++) if (q->it[i].used && read_by_itself(&q->it[i], who)) q->it[i].shown += (int)dt;
    for (int i = 0; i < WQ_N; i++) {
        struct wq_item *p = &q->it[i];
        if (!p->used) continue;
        if (p->gone && (seen(p) || now - p->off > WQ_WAIT)) p->used = 0;
        if (!p->player && p->most && (p->shown >= p->most || (!p->shown && now - p->at > WQ_OLD))) p->used = 0;      /* ours: over. The player's is kept while it stands, or it would come again */
        if (who == WQ_LIST && p->player && p->most && p->shown >= WQ_LISTED) p->shown = p->most;          /* nor the rest of it when the list is closed */
        if (!can(q, i, who)) { if (q->cur == i) q->cur = -1; continue; }
        n++;
        if (!seen(p)) { if (best < 0 || rank(p) < rank(&q->it[best]) || (rank(p) == rank(&q->it[best]) && p->gen > q->it[best].gen && best != q->cur)) best = i; }
    }
    struct wq_item *c = q->cur >= 0 ? &q->it[q->cur] : NULL;
    if (c && !seen(c) && (best < 0 || best == q->cur || rank(&q->it[best]) >= rank(c))) best = q->cur;      /* it has begun: let it be read */
    if (best < 0) {
        /* all seen: those that need something of you take turns, the others only while there is none of those */
        int need = 0;
        for (int i = 0; i < WQ_N; i++) need |= can(q, i, who) && q->it[i].grade > XRR_WARN_INFO;
        for (int s = 1; s <= WQ_N && turn < 0; s++) {
            int i = ((q->cur < 0 ? 0 : q->cur) + s) % WQ_N;
            if (can(q, i, who) && (!need || q->it[i].grade > XRR_WARN_INFO)) turn = i;
        }
        int stay = c && (!need || c->grade > XRR_WARN_INFO) && now - q->since < WQ_TURN;
        best = stay ? q->cur : turn;
    }
    if (best != q->cur) { q->cur = best; q->since = now; }
    for (int i = 0; i < WQ_N; i++) if (can(q, i, who)) { k++; if (i == best) nth = k; }
    *at = nth; *count = n;
    return best < 0 ? NULL : &q->it[best];
}
