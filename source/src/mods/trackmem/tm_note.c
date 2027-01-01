/* tm_note.c -- ExtendRR: Track Memory: a song's notes in memory (see trackmem.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "trackmem.h"
#include <stdlib.h>
#include <string.h>

const char *const tm_word[TM_WORDS] = {
    "avoid long echo", "avoid loops", "tempo changes", "ends suddenly",          /* first what can go wrong: the line on the screen is short */
    "long intro", "short intro", "vocal from the start", "no vocal", "long outro", "short outro",
    "opener", "warm up", "peak time", "last song", "always works", "try it again",
};

/* ---- songs ---- */
void tm_clean(char *o, size_t n, const char *t)      /* no tabs and line ends, and no half letter at the end */
{
    size_t k = 0;
    for (; *t && k + 1 < n; t++) o[k++] = (unsigned char)*t < 32 ? ' ' : *t;
    if (*t) { while (k && ((unsigned char)*t & 0xc0) == 0x80) t--, k--; }
    o[k] = 0;
}
void tm_blank(struct tm_rec *r, const char *title, const char *artist)
{
    memset(r, 0, sizeof *r);
    tm_clean(r->title, sizeof r->title, title); tm_clean(r->artist, sizeof r->artist, artist);
    r->vocal = r->out = -1; r->trim = TM_NO_TRIM;
}
int tm_is_blank(const struct tm_rec *r) { return !r->with[0] && !r->other[0] && !r->words && r->vocal < 0 && r->out < 0 && r->trim == TM_NO_TRIM && !r->stars; }
void tm_fill(struct tm_rec *r, const struct tm_rec *old)
{
    if (r->early && old) {
        if (!r->with[0]) memcpy(r->with, old->with, sizeof r->with);
        if (!r->other[0]) memcpy(r->other, old->other, sizeof r->other);
        if (r->vocal < 0) r->vocal = old->vocal;
        if (r->out < 0) r->out = old->out;
        if (r->trim == TM_NO_TRIM) r->trim = old->trim;
        if (!r->stars) r->stars = old->stars;
        r->words |= old->words;
    }
    r->early = 0;
}
struct tm_rec *tm_find(const struct tm_set *s, const char *title, const char *artist)
{
    char t[sizeof s->r->title], a[sizeof s->r->artist];
    tm_clean(t, sizeof t, title); tm_clean(a, sizeof a, artist);
    for (int i = 0; i < s->n; i++) if (!strcmp(s->r[i].title, t) && !strcmp(s->r[i].artist, a)) return &s->r[i];
    return NULL;
}
int tm_set_put(struct tm_set *s, const struct tm_rec *r)
{
    struct tm_rec *to = tm_find(s, r->title, r->artist);
    if (!to) {
        if (s->n >= TM_SONGS) return TM_MANY;
        if (s->n == s->room) { void *p = realloc(s->r, (size_t)(s->room + 64) * sizeof *s->r); if (!p) return TM_NO_MEMORY; s->r = p; s->room += 64; }
        to = &s->r[s->n++];
    }
    *to = *r;
    return 0;
}
void tm_free(struct tm_set *s) { free(s->r); memset(s, 0, sizeof *s); }
