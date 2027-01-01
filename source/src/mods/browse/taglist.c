/* taglist.c -- ExtendRR: TAG LIST (taglist.h): the list in memory, and which song it is on the sticks that are in.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * g_mx is held only to copy or to change the list, never while a stick is read or written, and nothing else is ever locked
 * meanwhile: it may be taken under g_lib_mx, never the other way round (as in upnext.c).
 *
 * The list has a number of its own (.id) and counts its changes (.rev). Neither says that one list came out of another: two sticks that are
 * copies of each other have the same number, and each was changed on another night (25 December: the playlists of one were gone). So a list
 * on a stick is written over only when it is to the letter one that this player has read or saved since power on, or when every song of it
 * is here. It takes the place of this one only when it has every song of this one. Else the two are joined, and the songs of both stay: one
 * too many is taken off with one press, one that is lost is lost.
 */
#include "taglist.h"

static struct xrr_played g_q[TAG_MAX]; static int g_n;           /* in order */
static unsigned g_nr, g_gen;                     /* g_gen: for the screen; also another number when only the slot of a song changed */
static uint32_t g_id; static unsigned g_rev;
static struct { struct tag_state is; uint32_t at; } g_known[16]; static uint32_t g_nk;            /* what sticks have or had, all of it in this list or taken off it here; at: when, and ON_ONE = a stick has it still */
#define ON_ONE 0x80000000u
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;

/* under g_mx */
static void news(void) { __atomic_add_fetch(&g_gen, 1, __ATOMIC_RELEASE); }
static void changed(void) { g_rev++; news(); }
static void take_at(int i) { memmove(&g_q[i], &g_q[i + 1], (size_t)(--g_n - i) * sizeof g_q[0]); }
static int by_nr(unsigned nr) { for (int i = 0; i < g_n; i++) if (g_q[i].nr == nr) return i; return -1; }
static int by_song(const struct xrr_played *s) { for (int i = 0; i < g_n; i++) if (brw_tag_alike(&g_q[i], s)) return i; return -1; }
static int put(const struct xrr_played *s)       /* at the end, unless it is there; 1 = it was put there */
{
    if (g_n >= TAG_MAX || by_song(s) >= 0) return 0;
    g_q[g_n] = *s;
    if (!++g_nr) g_nr = 1;
    g_q[g_n++].nr = g_nr;
    return 1;
}

int brw_tag_song(int kind, uint32_t id, int add_only)
{
    struct xrr_played s = { .id = id, .kind = (uint8_t)kind };
    int r = TAG_NONE, ti, n, i;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind);
    if (l && (ti = brw_lib_find(l, id)) >= 0) {
        const struct trk *t = &l->t[ti];
        r = TAG_FULL;
        s.file = xrr_history_file(l->pool + t->path); s.at = t->secs; s.bpm_x10 = (t->bpm_x100 + 5) / 10;
        snprintf(s.title, sizeof s.title, "%s", l->pool + t->title); snprintf(s.artist, sizeof s.artist, "%s", l->pool + t->artist); snprintf(s.key, sizeof s.key, "%s", l->pool + t->key);
    }
    pthread_mutex_unlock(&g_lib_mx);
    if (r == TAG_NONE) return r;
    pthread_mutex_lock(&g_mx);
    if ((i = by_song(&s)) >= 0) { if (!add_only) { take_at(i); changed(); } r = TAG_REMOVED; }
    else if (put(&s)) { changed(); r = TAG_ADDED; }
    n = g_n;
    pthread_mutex_unlock(&g_mx);
    if (!add_only) xrr_log("TAGLIST %s: %d songs", r == TAG_ADDED ? "added" : r == TAG_REMOVED ? "taken off" : "full", n);
    return r;
}
int brw_tag_off(unsigned nr)
{
    pthread_mutex_lock(&g_mx);
    const int i = by_nr(nr);
    if (i >= 0) { take_at(i); changed(); }
    const int n = g_n;
    pthread_mutex_unlock(&g_mx);
    if (i >= 0) xrr_log("TAGLIST taken off: %d songs", n);
    return i >= 0;
}
int brw_tag_clear(void)
{
    pthread_mutex_lock(&g_mx);
    const int n = g_n;
    g_n = 0; if (n) changed();
    pthread_mutex_unlock(&g_mx);
    if (n) xrr_log("TAGLIST cleared: %d songs", n);
    return n;
}
int brw_tag_move(unsigned nr, int by)
{
    pthread_mutex_lock(&g_mx);
    const int i = by_nr(nr); int to = i + by;
    if (i >= 0) {
        to = to < 0 ? 0 : to >= g_n ? g_n - 1 : to;
        if (to != i) {
            const struct xrr_played s = g_q[i];
            if (to > i) memmove(&g_q[i], &g_q[i + 1], (size_t)(to - i) * sizeof g_q[0]); else memmove(&g_q[to + 1], &g_q[to], (size_t)(i - to) * sizeof g_q[0]);
            g_q[to] = s; changed();
        }
    }
    pthread_mutex_unlock(&g_mx);
    return i < 0 ? -1 : to;
}

/* ------------------------------- for the file ------------------------------ */
unsigned brw_tag_rev(uint32_t *id)
{
    pthread_mutex_lock(&g_mx);
    const unsigned rev = g_rev;
    if (id) *id = g_id;
    pthread_mutex_unlock(&g_mx);
    return rev;
}
int brw_tag_get(tag_set *to)
{
    pthread_mutex_lock(&g_mx);
    to->id = g_id; to->rev = g_rev; to->n = g_n; to->whole = 1; to->newer = 0;
    memcpy(to->song, g_q, (size_t)g_n * sizeof g_q[0]);
    pthread_mutex_unlock(&g_mx);
    return to->n;
}
void brw_tag_name_it(uint32_t id) { pthread_mutex_lock(&g_mx); if (!g_id) g_id = id; pthread_mutex_unlock(&g_mx); }
static int known(const struct tag_state *s) { for (int i = 0; i < 16; i++) if (s->rev && g_known[i].is.id == s->id && g_known[i].is.rev == s->rev && g_known[i].is.sum == s->sum) return i; return -1; }
int brw_tag_known(const struct tag_state *is) { pthread_mutex_lock(&g_mx); const int i = known(is); pthread_mutex_unlock(&g_mx); return i >= 0; }
void brw_tag_kept(const struct tag_state *is, int on)
{
    if (!is->rev) return;
    pthread_mutex_lock(&g_mx);
    int i = known(is);
    if (i < 0) { i = 0; for (int k = 1; k < 16; k++) if (g_known[k].at < g_known[i].at) i = k; g_known[i].is = *is; }   /* the oldest goes, and first those that no stick has */
    g_known[i].at = (++g_nk & ~ON_ONE) | (on ? ON_ONE : 0);
    pthread_mutex_unlock(&g_mx);
}

static int join(const tag_set *f) { int put_n = 0; for (int i = 0; i < f->n; i++) put_n += put(&f->song[i]); return put_n; }
static int equal(const tag_set *f)               /* the same songs in the same order */
{
    int same = f->n == g_n;
    for (int i = 0; same && i < g_n; i++) same = brw_tag_alike(&g_q[i], &f->song[i]);
    return same;
}
int brw_tag_meet(const tag_set *f)
{
    int r, had, came = 0, more = 0, less = 0;    /* songs that only the stick has, and only this player */
    pthread_mutex_lock(&g_mx);
    had = g_n;
    const int mine = g_id && f->id == g_id;      /* this list, or a copy of it that went its own way */
    for (int i = 0; i < f->n; i++) more += by_song(&f->song[i]) < 0;
    for (int i = 0; mine && i < g_n; i++) { int k = 0; while (k < f->n && !brw_tag_alike(&g_q[i], &f->song[k])) k++; less += k == f->n; }
    if (!g_id && !g_rev && f->whole) r = TAG_THEIRS;              /* just switched on: the usual one */
    else if (mine && f->whole && f->rev == g_rev && equal(f)) r = TAG_SAME;
    else if (g_id && f->known) r = TAG_OURS;     /* what was taken off since then stays off */
    else if (mine && f->rev < g_rev && !more) r = TAG_OURS;
    else if (mine && f->whole && f->rev > g_rev && !less) r = TAG_THEIRS;
    else r = TAG_BOTH;
    if (r == TAG_BOTH && g_n + more > TAG_MAX) r = TAG_NOROOM;    /* some would be lost on the way: both stay as they are */
    if (r == TAG_THEIRS) { g_n = 0; came = join(f); g_id = f->id; g_rev = f->rev; news(); }
    else if (r == TAG_BOTH) {
        if (!g_id && f->id) {                    /* songs were tagged before the stick was read: they come behind those that are on it */
            struct xrr_played *first = g_n ? malloc((size_t)g_n * sizeof *first) : NULL; const int n = first ? g_n : 0;
            if (first) { memcpy(first, g_q, (size_t)n * sizeof *first); g_n = 0; }
            came = join(f);
            for (int i = 0; i < n; i++) put(&first[i]);
            free(first);
        } else came = join(f);
        if (!g_id) g_id = f->id;
        if (f->rev > g_rev) g_rev = f->rev;
        changed();
    }
    const int n = g_n;
    pthread_mutex_unlock(&g_mx);
    if (r == TAG_THEIRS || r == TAG_BOTH) xrr_log("TAGLIST %s: %d here before, %d came from the stick, %d songs now", r == TAG_BOTH ? "joined" : "read", had, came, n);
    return r;
}

/* ----------------------------- for the song list ---------------------------- */
static struct xrr_played g_c[TAG_MAX]; static int g_cn;          /* a copy. Menu thread */
static unsigned g_cgen = ~0u, g_found = ~0u;                     /* the g_gen of it; the g_lib_gen its songs were looked for in */

int brw_tag_news(void)
{
    if (g_cgen == __atomic_load_n(&g_gen, __ATOMIC_ACQUIRE)) return 0;
    pthread_mutex_lock(&g_mx);
    g_cn = g_n; g_cgen = g_gen; memcpy(g_c, g_q, (size_t)g_n * sizeof g_c[0]);
    pthread_mutex_unlock(&g_mx);
    g_found = ~0u;
    return 1;
}
int brw_tag_count(void) { return g_cn; }
const struct xrr_played *brw_tag_at(int i) { return &g_c[i]; }

static void of_song(struct xrr_played *s, const struct lib *l, const struct trk *t)       /* only what brw_tag_alike asks for */
{
    s->id = t->id; s->at = t->secs; s->bpm_x10 = 0; s->file = xrr_history_file(l->pool + t->path);
    snprintf(s->title, sizeof s->title, "%s", l->pool + t->title);
}
#ifndef SLOTS
#define SLOTS 1024                               /* a power of 2, twice TAG_MAX */
#endif
static uint16_t g_slot[SLOTS];                   /* a song of g_c + 1, by its file's name */
static int table(const uint8_t *left)            /* those that are left; how many */
{
    int n = 0;
    memset(g_slot, 0, sizeof g_slot);
    for (int i = 0; i < g_cn; i++) if (left[i]) { uint32_t h = g_c[i].file; while (g_slot[h & (SLOTS - 1)]) h++; g_slot[h & (SLOTS - 1)] = (uint16_t)(i + 1); n++; }
    return n;
}
/* the same song with another number: this stick was made anew, or is another one with the same songs. Once through the library */
static void by_file(const struct lib *l, uint8_t *left)
{
    if (!table(left)) return;
    for (uint32_t k = 0; k < l->n; k++) {
        const uint32_t file = xrr_history_file(l->pool + l->t[k].path); struct xrr_played s; int known = 0;
        for (uint32_t h = file; g_slot[h & (SLOTS - 1)]; h++) {
            const int i = g_slot[h & (SLOTS - 1)] - 1;
            if (!left[i] || g_c[i].file != file) continue;
            if (!known++) of_song(&s, l, &l->t[k]);
            if (brw_tag_alike(&g_c[i], &s)) { g_c[i].id = s.id; g_c[i].kind = (uint8_t)l->kind; left[i] = 0; }
        }
    }
}
int brw_tag_here(void)
{
    static uint8_t left[TAG_MAX];
    brw_tag_news();
    if (g_found == g_lib_gen) return g_cn;
    g_found = g_lib_gen;
    for (int i = 0, ti; i < g_cn; i++) {
        const struct lib *l = brw_hist_where(&g_c[i], &ti);
        left[i] = !l;
        if (l) g_c[i].kind = (uint8_t)l->kind;
    }
    for (int kind = 2; kind <= 3; kind++) { const struct lib *l = brw_lib_of(kind); if (l) by_file(l, left); }
    /* where they are now is worth knowing the next time, but not worth a write */
    pthread_mutex_lock(&g_mx);
    for (int i = 0; i < g_n; i++) if (i < g_cn && g_c[i].nr == g_q[i].nr) { g_q[i].id = g_c[i].id; g_q[i].kind = g_c[i].kind; }
    pthread_mutex_unlock(&g_mx);
    return g_cn;
}

void brw_tag_rows(brw_now *b, unsigned gen)
{
    for (int r = 0; b->tags && r < BRW_ROWS && b->v->top + r < b->n; r++) {
        const brw_play *p = &b->tags[b->v->top + r];
        b->place[r] = (uint8_t)((p->gone ? PLACE_OUT : PLACE_ON) + (p->src == 3 ? 3 : 2));
    }
    if (b->tags || !g_cn) return;
    pthread_mutex_lock(&g_lib_mx);
    for (int r = 0; g_lib_gen == gen && r < BRW_ROWS && b->v->top + r < b->n; r++) {        /* another library since: its numbers mean other songs */
        const int i = b->v->top + r;
        const struct lib *l = b->it[i].type == I_TRACK && !brw_gone(b, i) ? brw_lib_of(brw_src(b, i)) : NULL;
        const int ti = l ? brw_lib_find(l, b->it[i].key) : -1;
        if (ti < 0) continue;
        struct xrr_played s; of_song(&s, l, &l->t[ti]);
        for (int q = 0; q < g_cn; q++) if (g_c[q].file == s.file && brw_tag_alike(&g_c[q], &s)) { b->tagged |= 1u << r; break; }
    }
    pthread_mutex_unlock(&g_lib_mx);
}
