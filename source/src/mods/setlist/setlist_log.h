/* setlist_log.h -- ExtendRR: which tracks a recording holds, and since when. No player in here.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A track counts once it was heard for 20 s, from the moment it was first heard: fader up and playing.
 * A pause up to 10 s does not matter; after a longer one it starts over, so a short tease is not the
 * start. Once per load: going back and forth between two decks gives two lines, not ten. A track is the same
 * when its number and its file are: every track from a folder may have the number 0.
 */
#ifndef XRR_SETLIST_LOG_H
#define XRR_SETLIST_LOG_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define SL_MAX 200
#define SL_HEARD_MS 20000
#define SL_GAP_MS 10000
#define SL_STEP_MS 1000                   /* longer between two looks at a deck: not heard in between */
struct sl_track { long at; uint32_t id; uint8_t kind, text; unsigned bpm_x10; char title[120], artist[120], key[8]; uint32_t file; unsigned nr; };      /* at: ms into the file; text: title and the rest are known; file, nr: history.h */
struct sl_deck { uint64_t load; uint32_t id, file; uint8_t kind, listed; long since, heard, last; };         /* since -1 = not heard yet; file: history.h, 0 = not known */
struct sl_log { int n, lost, rolls; struct sl_deck d[2]; struct sl_track t[SL_MAX]; };      /* rolls: full, the oldest goes; else the new one is only counted */

static void sl_reset(struct sl_log *l) { l->n = l->lost = 0; memset(l->d, 0, sizeof l->d); l->d[0].since = l->d[1].since = -1; }

static void sl_list(struct sl_log *l, struct sl_deck *k)
{
    int p = l->n;
    k->listed = 1;
    while (p && l->t[p - 1].at > k->since) p--;
    if (p) {                                                                                /* loaded again right after itself */
        struct sl_track *t = &l->t[p - 1];
        if (t->id == k->id && t->kind == k->kind && (t->file == k->file || !t->file || !k->file)) { t->nr = 0; return; }       /* no line of its own, but it was heard again: another number */
    }
    if (l->n == SL_MAX && l->rolls && p) { memmove(&l->t[0], &l->t[1], (SL_MAX - 1) * sizeof l->t[0]); l->n--; p--; }
    if (l->n == SL_MAX) { l->lost++; return; }
    memmove(&l->t[p + 1], &l->t[p], (size_t)(l->n - p) * sizeof l->t[0]);
    memset(&l->t[p], 0, sizeof l->t[p]);
    l->t[p].at = k->since; l->t[p].id = k->id; l->t[p].kind = k->kind; l->t[p].file = k->file; l->n++;
}
/* deck d at now ms into the file. load: another number for every load, 0 = no track */
static void sl_feed(struct sl_log *l, int d, long now, uint64_t load, int kind, uint32_t id, uint32_t file, int heard)
{
    struct sl_deck *k = &l->d[d];
    if (load != k->load) *k = (struct sl_deck){ .load = load, .id = id, .kind = (uint8_t)kind, .since = -1, .last = now };
    k->file = file;
    if (!load || k->listed) return;
    if (!heard) { if (now - k->last > SL_GAP_MS) k->since = -1; return; }
    if (k->since < 0) { k->since = now; k->heard = 0; }
    else if (now - k->last <= SL_STEP_MS) k->heard += now - k->last;
    k->last = now;
    if (k->heard >= SL_HEARD_MS) sl_list(l, k);
}
/* the file ends: a short one with nothing listed gets what was heard most */
static void sl_finish(struct sl_log *l)
{
    struct sl_deck *k = l->d[1].since >= 0 && (l->d[0].since < 0 || l->d[1].heard > l->d[0].heard) ? &l->d[1] : &l->d[0];
    if (!l->n && k->load && k->since >= 0) sl_list(l, k);
}

static void sl_time(char *o, size_t cap, long ms)
{
    unsigned long s = ms > 0 ? (unsigned long)ms / 1000 : 0;
    if (s >= 3600) snprintf(o, cap, "%lu:%02lu:%02lu", s / 3600, s / 60 % 60, s % 60); else snprintf(o, cap, "%lu:%02lu", s / 60, s % 60);
}
/* "5:42 Artist - Title [125.5 BPM, 9A]" */
static void sl_line(const struct sl_track *t, char *o, size_t cap)
{
    char at[16], bpm[16] = "", more[40] = "";
    sl_time(at, sizeof at, t->at);
    if (t->bpm_x10) snprintf(bpm, sizeof bpm, t->bpm_x10 % 10 ? "%u.%u BPM" : "%u BPM", t->bpm_x10 / 10, t->bpm_x10 % 10);
    if (bpm[0] || t->key[0]) snprintf(more, sizeof more, " [%s%s%.7s]", bpm, bpm[0] && t->key[0] ? ", " : "", t->key);
    snprintf(o, cap, "%s %s%s%s%s", at, t->artist, t->artist[0] ? " - " : "", t->title[0] ? t->title : "Unknown track", more);
    for (; *o; o++) if ((unsigned char)*o < 32) *o = ' ';
}
/* the whole file; returns its length, cut to cap */
#define SL_LINE 320
static size_t sl_text(const struct sl_log *l, const char *name, long ms, char *o, size_t cap)
{
    char s[SL_LINE], at[16]; size_t n;
    sl_time(at, sizeof at, ms);
    n = (size_t)snprintf(o, cap, "%.100s, %s, %d track%s\n\n", name, at, l->n, l->n == 1 ? "" : "s");
    for (int i = 0; i < l->n && n + SL_LINE + 1 < cap; i++) { sl_line(&l->t[i], s, sizeof s); n += (size_t)snprintf(o + n, cap - n, "%s\n", s); }
    if (l->lost && n + 40 < cap) n += (size_t)snprintf(o + n, cap - n, "and %d more\n", l->lost);
    return n;
}
#endif
