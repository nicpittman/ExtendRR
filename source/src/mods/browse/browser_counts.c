/* browser_counts.c -- ExtendRR: how much is in a folder of playlists, on a stick and in all its playlists, and how a row says it:
 * "12 playlists | 1,840 songs".
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A folder counts everything below it, folders in it too. A song that is in two of its playlists counts once: it is one song. The reader
 * counts, once, when it has read the stick (brw_counts); the rows only show the numbers. An export can say anything, so the work has
 * an end: a folder that is in itself, or what comes after STEPS looks, is not counted, and its row says nothing.
 */
#include "browse_int.h"
#include "brw_look.h"

#define NONE  0xffffffffu
#define STEPS 4000000u                           /* songs and lists looked at in all: a large stick needs less than 100,000 */

struct tree { uint32_t *up, *kid, *next; };      /* of each list, as places in l->pl: its folder, the first one in it, the next one in the same folder */
static int cmp_id2(const void *a, const void *b) { const uint32_t *x = a, *y = b; return x[0] < y[0] ? -1 : x[0] > y[0]; }
static void grow_tree(const struct lib *l, const struct tree *t, uint32_t (*fold)[2])       /* fold: the folders' numbers and places, by number */
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < l->np; i++) { t->up[i] = t->kid[i] = t->next[i] = NONE; if (l->pl[i].folder) { fold[n][0] = l->pl[i].id; fold[n++][1] = i; } }
    qsort(fold, n, sizeof *fold, cmp_id2);
    for (uint32_t i = l->np; i-- > 0; ) {
        uint32_t lo = 0, hi = n, id = l->pl[i].parent;
        while (lo < hi) { const uint32_t m = (lo + hi) / 2; if (fold[m][0] < id) lo = m + 1; else hi = m; }
        if (lo == n || fold[lo][0] != id) continue;
        const uint32_t f = t->up[i] = fold[lo][1];
        t->next[i] = t->kid[f]; t->kid[f] = i;
    }
}
/* the songs of list p that have not got this mark yet; they get it */
static uint32_t fresh(const struct lib *l, const struct pls *p, uint32_t *seen, uint32_t mark)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < p->cnt; i++) { uint32_t *s = &seen[l->pl_trk[p->first + i]]; n += *s != mark; *s = mark; }
    return n;
}
/* everything below folder f. 0 = it has no end, or there is no work left */
static int below(struct lib *l, const struct tree *t, uint32_t f, uint32_t *seen, uint32_t *steps)
{
    uint32_t lists = 0, songs = 0, met = 0, i = t->kid[f];
    while (i != NONE) {
        const struct pls *p = &l->pl[i]; const uint32_t work = 1 + (p->folder ? 0 : p->cnt);
        if (++met > l->np || work > *steps) return 0;
        *steps -= work;
        if (!p->folder) { lists++; songs += fresh(l, p, seen, f + 1); }
        else if (t->kid[i] != NONE) { i = t->kid[i]; continue; }
        while (i != NONE && i != f && t->next[i] == NONE) i = t->up[i];
        if (i == f) break;
        i = i == NONE ? NONE : t->next[i];
    }
    l->pl[f].lists = lists; l->pl[f].songs = songs; l->pl[f].counted = 1;
    return 1;
}
void brw_counts(struct lib *l)
{
    const size_t np = l->np; uint32_t steps = STEPS, *m = calloc(np * 5 + l->n + 1, sizeof *m);
    l->lists = l->listed = 0;
    for (uint32_t i = 0; i < l->np; i++) { l->pl[i].counted = 0; l->lists += !l->pl[i].folder; }
    if (!m) { l->listed = NONE; return; }
    const struct tree t = { m, m + np, m + 2 * np }; uint32_t *seen = m + 5 * np;
    grow_tree(l, &t, (uint32_t (*)[2])(m + 3 * np));
    for (uint32_t i = 0; i < l->np; i++) if (l->pl[i].folder) below(l, &t, i, seen, &steps);
    for (uint32_t i = 0; i < l->np; i++) if (!l->pl[i].folder) l->listed += fresh(l, &l->pl[i], seen, l->np + 1);
    free(m);
}

/* ---- the rows ---- */
static int number(char *o, size_t cap, uint32_t n, const char *one)              /* "1,840 songs", "1 song" */
{
    const char *s = n == 1 ? "" : "s";
    if (n < 1000) return snprintf(o, cap, "%u %s%s", (unsigned)n, one, s);
    if (n < 1000000) return snprintf(o, cap, "%u,%03u %s%s", (unsigned)n / 1000, (unsigned)n % 1000, one, s);
    return snprintf(o, cap, "%u,%03u,%03u %s%s", (unsigned)n / 1000000, (unsigned)n / 1000 % 1000, (unsigned)n % 1000, one, s);
}
void brw_count_words(const struct item *it, int small, char *o, size_t cap)
{
    const int lists = it->type == I_CAT && it->key == C_PLAYLIST; int n = 0;
    o[0] = 0;
    if (small || !(lists || (it->type == I_CAT && it->key == C_TRACK) || it->type == I_SRC || it->type == I_FOLDER || it->type == I_PLAYLIST || it->type == I_FAV || it->type == I_HOME || it->type == I_UP)) {
        const uint32_t v = small && lists ? it->lists : it->cnt;
        if (v != NO_CNT) snprintf(o, cap, "%u", (unsigned)v);
        return;
    }
    if (it->type == I_FOLDER && !it->lists && !it->cnt) { snprintf(o, cap, "empty"); return; }
    if (it->lists) n = number(o, cap, it->lists, "playlist");
    if (it->cnt != NO_CNT && n >= 0 && (size_t)n + 4 < cap) { if (n) n += snprintf(o + n, cap - (size_t)n, " | "); number(o + n, cap - (size_t)n, it->cnt, "song"); }
}
