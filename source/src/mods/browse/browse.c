/* browse.c -- ExtendRR: browser research probe (d16, watch only).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * First step of the XZ-style browser port. Nothing here changes
 * what the player does; it only reads and logs:
 *
 *  1. Library: on each stick, PIONEER/rekordbox/export.pdb (or .PIONEER/...)
 *     is parsed with XZ Mods' reader (third_party/xz/pdb, MIT). Logged: track,
 *     playlist and history counts, parse time, memory. The file is opened, read
 *     and closed at once (never held open: the player must be able to unmount
 *     the stick at USB STOP). A compact id -> path table is kept for (2).
 *  2. Deck load records: stTotalWk 0x1e291a4 + 0x1610 + deck * 0x5c (stride
 *     from db::DbIF::request_DuplicateLoad). On every change: state and the
 *     music_id {node, device kind, browse kind, 0, track id}. The track id is
 *     looked up in the parsed libraries and the library path compared with the
 *     deck's real file path (PlayEngine) -> which device kind is which stick.
 *  3. Browser state: uiBrowse 0x1e2f67c (+0 mode, +4 device, +0x14 menu shown,
 *     +0x24 track info shown, +0x4c depth), logged on change.
 *  4. Screenshot on request (MODS menu, "Screenshot"): the visible page of fb0
 *     (800x480 RGB565) is copied to RAM as shot-N.raw; shot_file.c makes a
 *     picture on the stick out of it. fb0 is only read.
 *
 * d17: the export is read into RAM in one go, only after it has stayed the same
 * for 3 s (the player writes its history into it), and the reader indexes its
 * name tables once (100x faster, see third_party/xz/README.md).
 *
 * d18: the snapshot also keeps what the MODS browser (browser.c) shows: per
 * track artist/album/genre/key/BPM/length/rating/colour, the title order,
 * artist groups and the playlist tree with its entries (browse_int.h). Loads
 * go through the player's own load-by-id path (platform/decks.c rrp_load_id), confirmed from
 * the deck's load record.
 *
 * d19: the platform parts moved out, unchanged: stick scan and settle
 * (src/platform/media.c), deck records and load by id (src/platform/decks.c),
 * fault-safe reads (src/platform/peek.c); the watch-only logger and Screenshot
 * are in probe.c. This file keeps the library snapshot and the worker.
 *
 * d22 (lean line): the XZ shell is parked. The shell model (model.c) and the XZ
 * library copy (xzlib.c) are gone; BROWSE_ID looks the deck's track up in this
 * file's own table again (probe.c), and the MODS browser (browser.c) stays as
 * an option. The module starts only with browse = on.
 *
 * Settings: browse = on (default off); browse_media = <dir> (bench only,
 * replaces /media).
 */
#include "browse_int.h"
#include "taglist.h"
#include "../autoplay/autoplay.h"
#include "../stems/stembank.h"
#include "../../ask/open_library.h"
#include "../../platform/meminfo.h"
#include "../../platform/peek.h"
#include "pdb/pdb.h"                    /* XZ Mods, build/xz (third_party/xz) */

/* The reader's working room, given back after reading. By artist it takes about 105 bytes a song, a bit over a quarter of the file: 3 MB do for 30,000 songs */
#define ARENA       ((size_t)3u << 20)
#define ARENA_MOST  ((size_t)16u << 20)
static size_t arena_for(int64_t file) { size_t n = (size_t)file / 2; return n < ARENA ? ARENA : n > ARENA_MOST ? ARENA_MOST : n; }

/* -------------------------------- libraries ------------------------------- */
/* d17: the whole export.pdb is read into RAM with one read and the stick file
 * closed at once; the reader then works from memory. A new or changed file is
 * read only after it has stayed the same for SETTLE_MS (the player itself
 * writes its history into export.pdb), and the old library stays in use
 * until the new one has been read. */
struct lib *g_lib[MAX_LIBS];
pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER;
volatile unsigned g_lib_gen;

static void cpy(char *d, size_t n, const char *s) { size_t k = strlen(s); if (k >= n) k = n - 1; memcpy(d, s, k); d[k] = 0; }
static void lib_free(struct lib *l)
{
    if (l) { free(l->t); free(l->by_id); free(l->by_title); free(l->art); free(l->art_trk); free(l->pl); free(l->pl_trk); free(l->pool); free(l->more); free(l->hist); free(l->hist_trk); free(l->stems); free(l->stem_trk); free(l); }
}

/* What one library may take, whatever its export says: the same name can be used by any number of rows,
 * so 64 MB of file could ask for far more memory. A library over a limit is refused with a log line, and
 * the one read before stays in use. Texts take about 250 bytes a track (path, title, artist, album, genre,
 * key, analysis path), so 50,000 tracks need about 12 MB of the 32 MB; there is room for 670 bytes each. */
#define MAX_TRACKS  100000u              /* 60 bytes each */
#define MAX_LISTS   10000u               /* playlists and folders */
#define MAX_ENTRIES 2000000u             /* tracks in playlists, all together: 4 bytes each */
#define MAX_TEXT    1023u                /* bytes of one text */
#define MAX_POOL    ((size_t)32u << 20)  /* bytes of all texts */
#define MAX_HIST    1000u                /* HISTORY lists kept, the newest; over 10 times as many, or over */
#define MAX_PLAYED  200000u              /* ... this many songs on them: none (the library is not refused) */
#define MORE_TEXT   255u                 /* bytes of one comment or cover path */
#define MORE_POOL   ((size_t)4u << 20)   /* bytes of all of them; the rest are left empty, the library is not refused */
static const char *s_why;                /* the limit this read went over (worker thread only) */

struct mem { const uint8_t *p; size_t n; };
static int mem_fn(void *u, uint64_t off, void *b, size_t len)
{
    const struct mem *m = u;
    if (off > m->n || len > m->n - off) return -1;
    memcpy(b, m->p + off, len);
    return 0;
}
/* A path in the export is text from the stick, so it is held to that stick's own folder for such files.
 * path = what follows the stick's root: 1 = it is under PIONEER/<sub> (or .PIONEER, where the export
 * may be too) and never goes up with "..". */
static int stick_inside(const char *path, const char *sub)
{
    size_t n = !strncasecmp(path, "/PIONEER/", 9) ? 9 : !strncasecmp(path, "/.PIONEER/", 10) ? 10 : 0, k = strlen(sub);
    if (!n || strncasecmp(path + n, sub, k) || path[n + k] != '/' || !path[n + k + 1]) return 0;
    for (const char *p = path; (p = strstr(p, "/..")); p += 3) if (!p[3] || p[3] == '/') return 0;
    return 1;
}
static int pool_add(struct lib *l, const char *s, size_t n, uint32_t *at)
{
    if (n >= MAX_POOL - l->used) { s_why = "more than 32 MB of names and paths"; return -1; }
    if (l->used + n + 1 > l->cap) {
        size_t c = l->cap ? l->cap : 65536;
        while (c < l->used + n + 1) c *= 2;                  /* ends at MAX_POOL, a power of two */
        char *p = realloc(l->pool, c);
        if (!p) return -1;
        l->pool = p; l->cap = c;
    }
    if (n) memcpy(l->pool + l->used, s, n);
    l->pool[l->used + n] = 0;
    *at = (uint32_t)l->used; l->used += n + 1;
    return 0;
}
static int grow(void **p, uint32_t *cap, uint32_t need, size_t sz)       /* 0 = room for need items */
{
    if (need <= *cap) return 0;
    uint32_t c = *cap ? *cap : 64;
    while (c < need) { if (c > UINT32_MAX / 2) return -1; c *= 2; }
    if (c > SIZE_MAX / sz) return -1;
    void *q = realloc(*p, (size_t)c * sz);
    if (!q) return -1;
    *p = q; *cap = c;
    return 0;
}
/* a text over MAX_TEXT is cut between two characters; a path is left empty instead (no part of it names a file) */
static int text_add(struct lib *l, pdb_text t, int path, uint32_t *at)
{
    size_t n = t.len;
    if (n > MAX_TEXT) for (n = path ? 0 : MAX_TEXT; n && ((unsigned char)t.data[n] & 0xc0) == 0x80; ) n--;
    return pool_add(l, t.data, n, at);
}
#define PADD(l, txt, at) text_add(l, txt, 0, at)
#define PATHADD(l, txt, at) text_add(l, txt, 1, at)

/* A comment or cover path, kept apart from the other texts so that it can never cost a library: "" (0) when
 * there is no room. Many tracks share theirs (an album's cover, a shop's comment), so a text that is among
 * those met last is not kept again: seen = where they are, by hash. */
#define SEEN 512u
static uint32_t more_add(struct lib *l, uint32_t seen[SEEN], pdb_text t, int path)
{
    char b[MORE_TEXT + 1]; size_t n = t.len;
    if (n > MORE_TEXT) for (n = path ? 0 : MORE_TEXT; n && ((unsigned char)t.data[n] & 0xc0) == 0x80; ) n--;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) { b[i] = !path && (unsigned char)t.data[i] < ' ' ? ' ' : t.data[i]; h = (h ^ (unsigned char)b[i]) * 16777619u; }
    b[n] = 0;
    if (!b[0] || (path && !stick_inside(b, "Artwork"))) return 0;
    uint32_t *s = &seen[(h ^ h >> 16) % SEEN];
    if (*s && !strcmp(l->more + *s, b)) return *s;
    if (n + 2 > MORE_POOL - l->more_used) return 0;
    if (l->more_used + n + 2 > l->more_cap) {
        size_t c = l->more_cap ? l->more_cap * 2 : 65536;    /* a text is far smaller than that; ends at MORE_POOL */
        char *p = realloc(l->more, c);
        if (!p) return 0;
        l->more = p; l->more_cap = c;
        if (!l->more_used) l->more[l->more_used++] = 0;      /* offset 0 is "" */
    }
    memcpy(l->more + l->more_used, b, n + 1);
    *s = (uint32_t)l->more_used; l->more_used += n + 1;
    return *s;
}

struct collect { struct lib *l; uint32_t cap; int oom; uint32_t sample, comments, covers, seen[SEEN]; };
static void quiet(void);
#define LOOK_AGAIN 256u                          /* songs, some 40 ms on the player */
static int on_track(void *u, const pdb_track *t)
{
    struct collect *c = u; struct lib *l = c->l;
    if (l->n % LOOK_AGAIN == 0) { rrp_load_tick(); quiet(); }        /* this thread also says that a load is done: over a second later without this, and the deck says LOADING so long */
    if (l->n >= MAX_TRACKS) { s_why = "more than 100000 tracks"; return 1; }
    if (grow((void **)&l->t, &c->cap, l->n + 1, sizeof *l->t)) { c->oom = 1; return 1; }
    struct trk *k = &l->t[l->n];
    memset(k, 0, sizeof *k);
    if (PATHADD(l, t->file_path, &k->path) || PADD(l, t->title, &k->title) || PADD(l, t->artist, &k->artist) ||
        PADD(l, t->album, &k->album) || PADD(l, t->genre, &k->genre) || PADD(l, t->key, &k->key) || PADD(l, t->label, &k->label) ||
        PATHADD(l, t->analyze_path, &k->anlz)) { c->oom = 1; return 1; }
    k->keyn = (uint8_t)(xrr_keys_index(l->pool + k->key) + 1);
    k->id = t->id; k->bpm_x100 = t->bpm_x100; k->secs = t->duration_seconds; k->rating = t->rating; k->color = t->color_id;
    k->plays = t->play_count; k->year = t->year;
    k->comment = more_add(l, c->seen, t->comment, 0); k->cover = more_add(l, c->seen, t->artwork_path, 1);
    c->comments += k->comment != 0; c->covers += k->cover != 0;
    l->n++;
    k->added = brw_day(t->date_added.data, t->date_added.len);
    if (c->sample < 2) {                    /* two examples, so the log shows what the fields look like */
        c->sample++;
        xrr_log("BROWSE_DB   sample id=%u bpm=%u.%02u key='%.*s' %us rating=%u color=%u rate=%u kbps=%u title='%.*s' artist='%.*s' album='%.*s' art='%.*s' path='%.*s'",
                t->id, t->bpm_x100 / 100, t->bpm_x100 % 100, (int)t->key.len, t->key.data, t->duration_seconds, t->rating,
                t->color_id, t->sample_rate, t->bitrate, (int)(t->title.len > 60 ? 60 : t->title.len), t->title.data,
                (int)(t->artist.len > 40 ? 40 : t->artist.len), t->artist.data, (int)(t->album.len > 40 ? 40 : t->album.len), t->album.data,
                (int)(t->artwork_path.len > 60 ? 60 : t->artwork_path.len), t->artwork_path.data,
                (int)(t->file_path.len > 120 ? 120 : t->file_path.len), t->file_path.data);
    }
    return 0;
}
static int count_fn(void *u, const pdb_playlist *p) { uint32_t *c = u; c[p->is_folder ? 1 : 0]++; return 0; }

/* playlist tree, collected first (pdb calls are not reentrant), entries after */
struct plcol { struct lib *l; uint32_t cap; int oom; uint32_t cnt[2]; };
static int on_playlist(void *u, const pdb_playlist *p)
{
    struct plcol *c = u; struct lib *l = c->l;
    c->cnt[p->is_folder ? 1 : 0]++;
    if (l->np >= MAX_LISTS) { s_why = "more than 10000 playlists and folders"; return 1; }
    if (grow((void **)&l->pl, &c->cap, l->np + 1, sizeof *l->pl)) { c->oom = 1; return 1; }
    struct pls *q = &l->pl[l->np];
    memset(q, 0, sizeof *q);
    if (PADD(l, p->name, &q->name)) { c->oom = 1; return 1; }
    q->id = p->id; q->parent = p->parent_id; q->order = p->sort_order; q->folder = p->is_folder ? 1 : 0;
    l->np++;
    return 0;
}

/* sorting: qsort with a context in a static (only the worker thread sorts) */
static const struct lib *s_l;
static int cmp_id(const void *a, const void *b)
{ uint32_t x = s_l->t[*(const uint32_t *)a].id, y = s_l->t[*(const uint32_t *)b].id; return x < y ? -1 : x > y; }
/* as the player lists them (getRowset_Playlist 0x151d00): folders first, then playlists, each in rekordbox's order */
static int cmp_pl(const void *a, const void *b)
{
    const struct pls *x = a, *y = b;
    if (x->parent != y->parent) return x->parent < y->parent ? -1 : 1;
    if (x->folder != y->folder) return x->folder ? -1 : 1;
    if (x->order != y->order) return x->order < y->order ? -1 : 1;
    return x->id < y->id ? -1 : x->id > y->id;
}
struct ent { uint32_t sort, trk; };               /* one playlist entry; trk = its place in the track table */
static int cmp_ent(const void *a, const void *b)
{
    const struct ent *x = a, *y = b; uint32_t i = s_l->t[x->trk].id, j = s_l->t[y->trk].id;
    return x->sort < y->sort ? -1 : x->sort > y->sort ? 1 : (i > j) - (i < j);
}

/* d30 step 10 (d): the stock browser's cursor row (rr108.h UIB_*: title text only, no id) */
int xrr_brw_stem_songs(void)
{
    int n = 0;
    if (!xrr_browse_running() || !xrr_cfg_on("stems", 0)) return -1;
    pthread_mutex_lock(&g_lib_mx);
    for (int i = 0; i < MAX_LIBS; i++) if (g_lib[i]) n += (int)g_lib[i]->nstem_trk;
    pthread_mutex_unlock(&g_lib_mx);
    return n;
}
int xrr_brw_stock_stems(void)
{
    if (!xrr_browse_running()) return -1;
    static char last[UIB_LINE_TEXT_MAX * 4]; static int last_kind = -1, last_res; static unsigned last_gen;
    uint32_t mode, dev, list, cur, w;
    if (rrp_peek_word(UI_BROWSE, &mode) || mode != UIB_MODE_LIST) return -1;
    if (rrp_peek_word(UI_BROWSE + 4, &dev) || rrp_peek_word(UI_BROWSE + UIB_ACTIVE_LIST, &list) || list > 1 ||
        rrp_peek_word(UI_BROWSE + UIB_CURSOR + 4 * list, &cur) || cur >= UIB_ROWS) return 0;
    if (!xrr_cfg_on("stems", 0)) return 0;
    int kind = dev == 3 ? 2 : dev == 2 ? 3 : 0;             /* uiBrowse device 3 = USB1 (music_id kind 2), 2 = USB2 */
    if (!kind) return 0;
    uint32_t line = UIB_LINES + list * UIB_LIST_STRIDE + (cur + 1) * UIB_LINE_STRIDE;
    if (rrp_peek_word(line, &w) || !((w >> (8 * UIB_LINE_FLAGS)) & UIB_LINE_TRACK)) return 0;
    uint32_t lw; uint16_t u[UIB_LINE_TEXT_MAX];
    if (rrp_peek_word(line + UIB_LINE_LEN, &lw)) return 0;
    unsigned n = lw & 0xffff;
    if (!n || n > UIB_LINE_TEXT_MAX || rrp_peek(line + UIB_LINE_TEXT, u, n * 2)) return 0;
    char t[UIB_LINE_TEXT_MAX * 4];
    if (brw_utf8(u, n, t, sizeof t)) return 0;
    if (kind == last_kind && g_lib_gen == last_gen && !strcmp(t, last)) return last_res;
    int has = 0, other = 0;
    pthread_mutex_lock(&g_lib_mx);
    for (int i = 0; i < MAX_LIBS; i++) {
        const struct lib *l = g_lib[i];
        if (!l || l->kind != kind || !l->nstems) continue;
        for (uint32_t k = 0; k < l->n; k++)
            if (!strcmp(l->pool + l->t[k].title, t)) { if (brw_lib_has_stems(l, l->t[k].id)) has++; else other++; }
    }
    pthread_mutex_unlock(&g_lib_mx);
    last_res = has && !other;
    snprintf(last, sizeof last, "%s", t); last_kind = kind; last_gen = g_lib_gen;
    return last_res;
}

int brw_lib_has_stems(const struct lib *l, uint32_t id)
{
    uint32_t lo = 0, hi = l ? l->nstems : 0;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (l->stems[m] < id) lo = m + 1; else hi = m; }
    return l && lo < l->nstems && l->stems[lo] == id;
}

int brw_lib_find(const struct lib *l, uint32_t id)
{
    if (!l || !l->by_id) return -1;
    uint32_t lo = 0, hi = l->n;
    while (lo < hi) {
        uint32_t m = (lo + hi) / 2, v = l->t[l->by_id[m]].id;
        if (v == id) return (int)l->by_id[m];
        if (v < id) lo = m + 1; else hi = m;
    }
    return -1;
}

/* The entries of all playlists, in two passes over the export's table: counted, then filed by playlist. (Asked
 * for one playlist at a time, the reader passes over the whole table twice for each: 100 s for 226 playlists.) */
struct plent { uint32_t id, all, n, at, put; };     /* all = entries listed; n = those in the track table, from e[at] */
struct ents { const struct lib *l; struct plent *p; uint32_t np; struct ent *e; };
static int cmp_plent(const void *a, const void *b)
{ const struct plent *x = a, *y = b; return (x->id > y->id) - (x->id < y->id); }
static struct plent *plent_find(const struct ents *x, uint32_t id)
{
    uint32_t lo = 0, hi = x->np;
    while (lo < hi) { uint32_t m = (lo + hi) / 2; if (x->p[m].id < id) lo = m + 1; else hi = m; }
    return lo < x->np && x->p[lo].id == id ? &x->p[lo] : NULL;
}
static int on_entry(void *u, uint32_t list, const pdb_entry *e)
{
    struct ents *x = u; struct plent *p = plent_find(x, list);
    if (!p) return 0;
    int t = brw_lib_find(x->l, e->track_id);
    if (!x->e) { p->all++; p->n += t >= 0; }
    else if (t >= 0 && p->put < p->n) x->e[p->at + p->put++] = (struct ent){ e->sort_order, (uint32_t)t };
    return 0;
}
/* The caller lists the ids in p (the rest 0) and frees p and e. 0 = ok, -1 = no memory, -2 = more than max */
static int ents_read(pdb *db, struct ents *x, int history, uint32_t max)
{
    if (!x->np) return 0;                              /* no playlists: the table is not looked at */
    qsort(x->p, x->np, sizeof *x->p, cmp_plent);       /* an id listed twice: plent_find takes the first */
    pdb_each_entry(db, history, on_entry, x);
    uint32_t total = 0;                                /* the file's 64 MB hold fewer than 2^32 */
    for (uint32_t i = 0; i < x->np; i++) { x->p[i].at = total; total += x->p[i].n; }
    if (total > max) return -2;
    x->e = malloc(((size_t)total + 1) * sizeof *x->e);
    if (!x->e) return -1;
    pdb_each_entry(db, history, on_entry, x);
    return 0;
}

/* Read again while the stick is in: the player has written a song into its history, all the rest is as it was. The two orders
 * by name take three quarters of a reading (on a unit 1.6 s of 2.1 at best), so they are taken over from the library read before
 * when all songs are the same, in the same places. 1 = done, 0 = sort them, -1 = no memory */
static int s_kept;                               /* it was so for the library read last */
static const struct lib *s_before;               /* this file as read before, NULL = never. Only the worker frees one */
static int views_kept(struct lib *l)
{
    const struct lib *o = s_before;
    if (!o || o->n != l->n || !o->na) return 0;
    for (uint32_t i = 0; i < l->n; i++) {
        const struct trk *a = &l->t[i], *b = &o->t[i];
        if (a->id != b->id || strcmp(l->pool + a->title, o->pool + b->title) || strcmp(l->pool + a->artist, o->pool + b->artist)) return 0;
    }
    l->art = malloc((size_t)o->na * sizeof *l->art);
    if (!l->art) return -1;
    for (; l->na < o->na; l->na++) {
        struct grp *g = &l->art[l->na]; const char *t = o->pool + o->art[l->na].name;
        *g = o->art[l->na];
        if (pool_add(l, t, strlen(t), &g->name)) return -1;
    }
    memcpy(l->by_title, o->by_title, (size_t)l->n * 4); memcpy(l->art_trk, o->art_trk, (size_t)l->n * 4);
    return 1;
}

/* the browser's views: title order, artists, playlist tree with its entries. 0 = ok; at = when each was done */
static int build_views(pdb *db, struct lib *l, uint32_t *n_ent, uint32_t *n_missing, long at[3])
{
    *n_ent = *n_missing = 0;
    l->by_id = malloc((size_t)l->n * 4); l->by_title = malloc((size_t)l->n * 4); l->art_trk = malloc((size_t)l->n * 4);
    if (!l->by_id || !l->by_title || !l->art_trk) return -1;
    for (uint32_t i = 0; i < l->n; i++) l->by_id[i] = i;
    s_l = l; qsort(l->by_id, l->n, 4, cmp_id);

    size_t mk = pdb_mark(db);
    pdb_index ix;
    uint32_t k = 0;
    s_kept = views_kept(l);
    if (s_kept < 0) return -1;
    if (s_kept) { at[0] = at[1] = xrr_now_ms(); goto lists; }
    int no = pdb_build_index(db, PDB_TRACK, &ix);
    if (no) xrr_log("BROWSE_VIEW %s: %u songs are not sorted by title (rc=%d)", l->file, l->n, no);
    else
        for (size_t i = 0; i < ix.count && k < l->n; i++) { int t = brw_lib_find(l, ix.entries[i].track_id); if (t >= 0) l->by_title[k++] = (uint32_t)t; }
    if (k != l->n) { for (uint32_t i = 0; i < l->n; i++) l->by_title[i] = i; }      /* index failed: export order */
    pdb_reset(db, mk);
    at[0] = xrr_now_ms();

    uint32_t acap = 0; k = 0;
    no = pdb_build_index(db, PDB_ARTIST, &ix);
    if (no) xrr_log("BROWSE_VIEW %s: no artists for %u songs (rc=%d)", l->file, l->n, no);
    else
        for (size_t i = 0; i < ix.count && k < l->n; i++) {
            int t = brw_lib_find(l, ix.entries[i].track_id);
            if (t < 0) continue;
            if (!l->na || l->art[l->na - 1].gid != ix.entries[i].group_id) {
                if (grow((void **)&l->art, &acap, l->na + 1, sizeof *l->art)) { pdb_reset(db, mk); return -1; }
                struct grp *g = &l->art[l->na++];
                g->gid = ix.entries[i].group_id; g->first = k; g->cnt = 0;
                if (PADD(l, ix.entries[i].name, &g->name)) { pdb_reset(db, mk); return -1; }
            }
            l->art_trk[k++] = (uint32_t)t; l->art[l->na - 1].cnt++;
        }
    pdb_reset(db, mk);
    at[1] = xrr_now_ms();

lists:
    if (l->np) qsort(l->pl, l->np, sizeof *l->pl, cmp_pl);
    struct ents x = { l, calloc((size_t)l->np + 1, sizeof *x.p), 0, NULL };
    for (uint32_t i = 0; x.p && i < l->np; i++) if (!l->pl[i].folder) x.p[x.np++].id = l->pl[i].id;
    int rc = x.p ? ents_read(db, &x, 0, MAX_ENTRIES) : -1;
    if (rc == -2) s_why = "more than 2000000 playlist entries";
    uint32_t ecap = 0;
    for (uint32_t i = 0; !rc && i < l->np; i++) {
        struct pls *p = &l->pl[i];
        p->first = *n_ent; p->cnt = 0;
        if (p->folder) continue;
        const struct plent *f = plent_find(&x, p->id);
        if (!f || !f->all) continue;
        if (f->all > MAX_ENTRIES - *n_ent) { s_why = "more than 2000000 playlist entries"; rc = -1; break; }
        if (grow((void **)&l->pl_trk, &ecap, *n_ent + f->all, 4)) { rc = -1; break; }
        qsort(x.e + f->at, f->put, sizeof *x.e, cmp_ent);
        for (uint32_t q = 0; q < f->put; q++) l->pl_trk[(*n_ent)++] = x.e[f->at + q].trk;
        p->cnt = f->put; *n_missing += f->all - f->put;
    }
    free(x.p); free(x.e);
    at[2] = xrr_now_ms();
    return rc;
}

/* The player's own HISTORY lists. It writes them while it runs, so they come last, when the library is complete,
 * and whatever is wrong with them costs only them. The numbers first, then the names of those kept: the player
 * counts up, and the file has no dates. */
struct hist { struct lib *l; struct ents x; uint32_t cap, *seen; const char *why; };
static int on_hist_id(void *u, const pdb_playlist *p)
{
    struct hist *h = u;
    if (h->x.np >= 10 * MAX_HIST) h->why = "too many lists";
    else if (grow((void **)&h->x.p, &h->cap, h->x.np + 1, sizeof *h->x.p)) h->why = "no memory";
    else h->x.p[h->x.np++] = (struct plent){ .id = p->id };
    return h->why != NULL;
}
static int on_hist_name(void *u, const pdb_playlist *p)
{
    struct hist *h = u; const struct plent *f = plent_find(&h->x, p->id);
    struct grp *g = f ? &h->l->hist[h->x.np - 1 - (uint32_t)(f - h->x.p)] : NULL;
    if (g && !g->name) g->name = more_add(h->l, h->seen, p->name, 0);
    return 0;
}
static void hist_read(pdb *db, struct lib *l, uint32_t seen[SEEN], const char *file)
{
    long t0 = xrr_now_ms();
    struct hist h = { .l = l, .x = { .l = l }, .seen = seen };
    struct ents *x = &h.x;
    uint32_t n = 0, k = 0, listed = 0;
    int rc = pdb_each_history(db, on_hist_id, &h);
    if (!h.why && rc != PDB_OK) h.why = "its lists cannot be read";
    if (!h.why && x->np) {
        qsort(x->p, x->np, sizeof *x->p, cmp_plent);
        for (uint32_t i = 0; i < x->np; i++) if (!n || x->p[n - 1].id != x->p[i].id) x->p[n++] = x->p[i];
        if (n > MAX_HIST) memmove(x->p, x->p + n - MAX_HIST, MAX_HIST * sizeof *x->p);
        x->np = n > MAX_HIST ? MAX_HIST : n;
        rc = ents_read(db, x, 1, MAX_PLAYED);
        l->hist = calloc(x->np, sizeof *l->hist);
        for (uint32_t i = 0; i < x->np; i++) k += x->p[i].n;
        if (!rc) l->hist_trk = malloc(((size_t)k + 1) * 4);
        if (rc == -2) h.why = "too many songs"; else if (rc || !l->hist || !l->hist_trk) h.why = "no memory";
    }
    k = 0;
    for (uint32_t i = 0; !h.why && i < x->np; i++) {
        struct plent *f = &x->p[x->np - 1 - i];
        l->hist[i] = (struct grp){ f->id, 0, k, f->put };
        qsort(x->e + f->at, f->put, sizeof *x->e, cmp_ent);
        for (uint32_t q = 0; q < f->put; q++) l->hist_trk[k++] = x->e[f->at + q].trk;
        listed += f->all;
    }
    if (!h.why && x->np) { pdb_each_history(db, on_hist_name, &h); l->nh = x->np; }
    free(x->p); free(x->e);
    if (h.why) xrr_log("BROWSE_HISTORY %s: not used: %s", file, h.why);
    else xrr_log("BROWSE_HISTORY %s: %u lists, %u songs (%u not in the track table), %ld ms", file, l->nh, k, listed - k, xrr_now_ms() - t0);
}

/* A library that is read again (after each played song: the player keeps its history in the same file) can wait until no deck
 * loads: then the stick and the processor are the player's. The first reading does not wait, a waveform may wait for it. */
#define QUIET_MOST_MS 10000                      /* in all, for one reading: a record that says "loading" for ever stops nothing */
#define READ_STEP (256u << 10)
static long s_quiet;                             /* what is left of it, 0 = do not wait */
int xrr_browse_loads(void) { return rrp_deck_loading(0) || rrp_deck_loading(1); }
static void quiet(void)
{
    for (; s_quiet > 0 && xrr_browse_loads(); s_quiet -= 100) { rrp_load_tick(); usleep(100 * 1000); }
}

/* NULL = could not read or parse (logged); *changed = the file changed while being read */
#define LEAVE_MB  40
static int mem_left(void)                        /* MB, -1 = cannot tell */
{
    char b[1024]; int fd = open("/proc/meminfo", O_RDONLY | O_CLOEXEC); if (fd < 0) return -1;
    ssize_t n = read(fd, b, sizeof b - 1); close(fd); if (n <= 0) return -1;
    b[n] = 0; return strstr(b, "MemFree:") ? (int)rrp_mem_left_mb(b, NULL) : -1;
}
static struct lib *lib_load(const char *dir, const char *file, const struct rrp_fst *st, int *changed)
{
    long t0 = xrr_now_ms();
    *changed = 0; s_why = NULL;
    if (st->size <= 0 || st->size > (64 << 20)) { xrr_log("BROWSE_DB %s: size %lld refused", file, (long long)st->size); return NULL; }
    /* A large library is asked for like the other large things: 40 MB stay for the player. A read that fails is tried again later */
    size_t room = arena_for(st->size); int left = mem_left(), need = (int)(st->size >> 20) + 1;
    if (left >= 0 && left < need + (int)(room >> 20) + LEAVE_MB) room = ARENA;             /* rather a long list without artists than none */
    need += (int)(room >> 20);
    if (left >= 0 && left < need + LEAVE_MB) {
        static struct rrp_fst said; if (!rrp_fst_same(&said, st)) xrr_log("BROWSE_DB %s: not read yet, it needs %d MB and %d MB are left", file, need, left);
        said = *st; *changed = 1; return NULL;
    }
    uint8_t *img = malloc((size_t)st->size);
    struct lib *l = calloc(1, sizeof *l);
    void *arena = malloc(room);
    int fd = open(file, O_RDONLY);
    if (!img || !l || !arena || fd < 0) {
        xrr_log("BROWSE_DB %s: cannot read (%s)", file, fd < 0 ? "open failed" : "no memory");
        if (fd >= 0) { close(fd); *changed = 1; }
        free(img); free(arena); lib_free(l); return NULL;
    }
    size_t got = 0;
    while (got < (size_t)st->size) {
        size_t left = (size_t)st->size - got;
        quiet();
        ssize_t k = pread(fd, img + got, left < READ_STEP ? left : READ_STEP, (off_t)got);
        if (k <= 0) break;
        got += (size_t)k;
    }
    close(fd);                                   /* never hold the stick */
    long t_read = xrr_now_ms() - t0;
    struct rrp_fst after;
    if (got != (size_t)st->size || rrp_file_stat(file, &after) || after.size != st->size || after.mtime != st->mtime || after.ino != st->ino) {
        *changed = 1;
        xrr_log("BROWSE_DB %s: changed or short while reading (%zu of %lld bytes) -- will read again", file, got, (long long)st->size);
        free(img); free(arena); lib_free(l); return NULL;
    }
    cpy(l->dir, sizeof l->dir, dir); cpy(l->file, sizeof l->file, file); l->st = *st; l->kind = rrp_media_kind(dir);
    struct mem m = { img, got }; pdb *db = NULL;
    int rc = pdb_open(&db, mem_fn, &m, (uint64_t)got, arena, room);
    long t1 = xrr_now_ms(), t2 = t1, t3 = t1, tv[3] = { 0, 0, 0 };
    struct collect c = { .l = l };
    struct plcol pc = { l, 0, 0, { 0, 0 } };
    uint32_t hi[2] = { 0, 0 }, ne = 0, nmiss = 0;
    int rt = -99, rp = -99, rh = -99, rv = -99;
    if (rc == PDB_OK) {
        quiet();
        rt = pdb_each_track(db, on_track, &c);
        quiet();
        t2 = xrr_now_ms();
        rp = pdb_each_playlist(db, on_playlist, &pc);
        rh = pdb_each_history(db, count_fn, hi);
        rrp_load_tick();
        t3 = xrr_now_ms();
        if (!c.oom && !pc.oom && !s_why && l->n) rv = build_views(db, l, &ne, &nmiss, tv);
    }
    pdb_stats s = db ? pdb_get_stats(db) : (pdb_stats){ 0, 0, 0, 0 };
    size_t mem = db ? pdb_memory_used(db) : 0;
    long tc = xrr_now_ms();
    if (!rv) brw_counts(l);                      /* what its folders say */
    tc = xrr_now_ms() - tc;
    long t_all = xrr_now_ms() - t0;
    if (!rv) hist_read(db, l, c.seen, file);
    free(arena);
    size_t ours = l->used + l->more_used + (size_t)l->n * (sizeof *l->t + 12) + (size_t)l->na * sizeof *l->art + (size_t)l->np * sizeof *l->pl + (size_t)ne * 4;
    xrr_log("BROWSE_DB %s: %ld bytes, device kind %d, open rc=%d, tracks %u (rc=%d%s), playlists %u + folders %u (rc=%d), histories %u (rc=%d), "
            "corrupt pages %llu, io errors %llu, reader %zu bytes, our table %zu KB, read %ld ms, total %ld ms",
            file, (long)st->size, l->kind, rc, l->n, rt, s_why ? " REFUSED" : c.oom || pc.oom ? " NO MEMORY" : "", pc.cnt[0], pc.cnt[1], rp, hi[0] + hi[1], rh,
            (unsigned long long)s.corrupt_pages, (unsigned long long)s.io_errors, mem, ours / 1024, t_read, t_all);
    xrr_log("BROWSE_VIEW %s: %u artists, %u playlist entries (%u not in the track table), views rc=%d", file, l->na, ne, nmiss, rv);
    if (!rv) xrr_log("BROWSE_TIME %s: file %ld ms, names %ld, tracks %ld, playlists %ld, by title %ld, by artist %ld, playlist entries %ld, folders %ld%s",
                     file, t_read, t1 - t0 - t_read, t2 - t1, t3 - t2, tv[0] - t3, tv[1] - tv[0], tv[2] - tv[1], tc, s_kept ? "; the same songs: their orders were kept" : "");
    if (!rv) xrr_log("BROWSE_MORE %s: comments on %u tracks, covers on %u, %zu KB", file, c.comments, c.covers, l->more_used / 1024);
    free(img);
    if (s_why) xrr_log("BROWSE_DB %s: refused: %s -- a library read from this stick before stays in use", file, s_why);
    if (rc != PDB_OK || !l->n || c.oom || pc.oom || s_why || rv != 0) { lib_free(l); return NULL; }
    return l;
}

static int lib_put(const char *file, struct lib *l)             /* replace or add; frees the old one. 1 = stored */
{
    struct lib *old = NULL;
    brw_ranks(l);                                                /* for the browser's orders */
    pthread_mutex_lock(&g_lib_mx);
    int slot = -1;
    for (int i = 0; i < MAX_LIBS; i++) if (g_lib[i] && !strcmp(g_lib[i]->file, file)) slot = i;
    if (slot < 0) for (int i = 0; i < MAX_LIBS; i++) if (!g_lib[i]) { slot = i; break; }
    if (slot >= 0) { old = g_lib[slot]; g_lib[slot] = l; l = NULL; g_lib_gen++; }
    pthread_mutex_unlock(&g_lib_mx);
    int stored = l == NULL;
    lib_free(old); lib_free(l);
    return stored;
}

/* the stick scan (platform/media.c) calls these from the worker */
static char g_found[RRP_MEDIA_MAX][512];      /* d35: stick roots with an export this scan (under g_lib_mx) */
static int g_nfound;
static int g_scanned;                         /* d39: the first stick scan is done (under g_lib_mx) */
static int g_reading;                         /* a library is being read (under g_lib_mx) */
static void set_reading(int on) { pthread_mutex_lock(&g_lib_mx); g_reading = on; pthread_mutex_unlock(&g_lib_mx); }
static void on_found(const struct rrp_export *e, int nf)           /* gone: drop the library */
{
    pthread_mutex_lock(&g_lib_mx);
    g_nfound = 0;
    for (int j = 0; j < nf && g_nfound < RRP_MEDIA_MAX; j++) memcpy(g_found[g_nfound++], e[j].dir, sizeof g_found[0]);
    g_scanned = 1;
    pthread_mutex_unlock(&g_lib_mx);
    for (int i = 0; i < MAX_LIBS; i++) {
        struct lib *l = g_lib[i];
        if (!l) continue;
        int there = 0;
        for (int j = 0; j < nf; j++) if (!strcmp(e[j].file, l->file)) there = 1;
        if (!there) {
            xrr_log("BROWSE_DB %s: gone -- dropped", l->file);
            xrr_autoplay_drop(l->kind);
            pthread_mutex_lock(&g_lib_mx); g_lib[i] = NULL; g_lib_gen++; pthread_mutex_unlock(&g_lib_mx);
            lib_free(l);
        }
    }
}
static int on_current(const char *file, const struct rrp_fst *st)
{
    int current = 0;
    pthread_mutex_lock(&g_lib_mx);
    for (int i = 0; i < MAX_LIBS; i++) if (g_lib[i] && !strcmp(g_lib[i]->file, file) && rrp_fst_same(&g_lib[i]->st, st)) current = 1;
    pthread_mutex_unlock(&g_lib_mx);
    return current;
}
static int on_load(const char *dir, const char *file, const struct rrp_fst *st, int *changed)
{
    s_before = NULL;
    for (int i = 0; i < MAX_LIBS; i++) if (g_lib[i] && !strcmp(g_lib[i]->file, file)) s_before = g_lib[i];      /* only this thread changes them */
    s_quiet = s_before ? QUIET_MOST_MS : 0;
    set_reading(1);
    struct lib *l = lib_load(dir, file, st, changed);
    s_before = NULL;
    if (l) lib_put(file, l);
    set_reading(0);
    return l != NULL;
}
static const rrp_media_client MEDIA = { on_found, on_current, on_load };

/* ------------------------------- for the menu ------------------------------ */
static volatile int g_running, g_off;          /* g_off: browse = off while running */
int xrr_browse_running(void) { return g_running && !g_off; }

/* d30 step 10 (d): with stems = on, each library gets the track ids its stick's
 * CDJMODS/index.json lists (the stems mark in both browsers); with it off, they go. Every 2 s
 * (a setting change applies at the next mod stick insert, a library read at once). An index.json that is
 * there but could not be read is tried again (3 times, 10 s apart: the stick is busiest right after the
 * insert), so one read error does not cost the marks until the next insert. */
#define STEMS_TRIES 3
#define STEMS_AGAIN_MS 10000
static void stems_follow(long now)
{
    static long last;
    if (now - last < 2000) return;
    last = now;
    int want = xrr_cfg_on("stems", 0);
    for (int i = 0; i < MAX_LIBS; i++) {
        char dir[512]; struct lib *l;
        pthread_mutex_lock(&g_lib_mx);
        l = g_lib[i];
        int need = l && want != l->stems_read && (!want || now >= l->stems_at);
        if (need) memcpy(dir, l->dir, sizeof dir);
        pthread_mutex_unlock(&g_lib_mx);
        if (!need) continue;
        uint32_t *ids = NULL, n = 0; int sr = 0;
        if (want) sr = stm_index_ids(dir, &ids, &n);
        uint32_t marked = 0; int again = 0;
        pthread_mutex_lock(&g_lib_mx);
        if (g_lib[i] == l) {
            again = want && sr < 0 && l->stems_tries < STEMS_TRIES;
            if (again) { l->stems_tries++; l->stems_at = now + STEMS_AGAIN_MS; }
            else { l->stems_read = want; if (!want) { l->stems_tries = 0; l->stems_at = 0; } }
            free(l->stems); l->stems = ids; l->nstems = n; ids = NULL;
            free(l->stem_trk); l->stem_trk = NULL; l->nstem_trk = 0;
            if (want) for (uint32_t k = 0; k < l->n; k++) marked += brw_lib_has_stems(l, l->t[k].id);
            if (marked && (l->stem_trk = malloc(marked * sizeof *l->stem_trk))) for (uint32_t k = 0; k < l->n && l->nstem_trk < marked; k++) if (brw_lib_has_stems(l, l->t[l->by_title[k]].id)) l->stem_trk[l->nstem_trk++] = l->by_title[k];
            g_lib_gen++;
        }
        pthread_mutex_unlock(&g_lib_mx);
        free(ids);
        if (want && sr) xrr_log("BROWSE_STEMS %s: %s", dir, sr > 0 ? "index.json read" : again ? "index.json refused, tried again in 10 s" : "index.json refused (no stems marks)");
        if (want && sr > 0) xrr_log("BROWSE_STEMS %s: %u tracks have a stems bank listed", dir, marked);
    }
}

/* A symlink on the stick (HFS+ has them) could still lead out of that folder: file (cap bytes) becomes
 * the path with every link resolved, which must be inside too. 0 = ok; -1 = no such file, or outside */
static int stick_resolve(const char *dir, const char *sub, char *file, size_t cap)
{
    char *root = realpath(dir, NULL), *real = realpath(file, NULL);
    size_t rl = root ? strlen(root) : 0, n = real ? strlen(real) + 1 : 0;
    int ok = root && real && n <= cap && !strncmp(real, root, rl) && stick_inside(real + rl, sub);
    if (ok) memcpy(file, real, n);
    else if (root && real) xrr_log("BROWSE_ANLZ %s is a link out of the stick's %s folder -- not used", file, sub);
    free(root); free(real);
    return ok ? 0 : -1;
}

/* d34: the analysis file of the track the deck reads (source = the reader's absolute path, e.g.
 * /media/usb1/sdb1/Contents/...): the library whose stick holds it, the track with that file path,
 * its analyze path from the export. 0 = found (out = absolute ANLZ0000.DAT path, inside that stick's
 * PIONEER/USBANLZ); -1 = the stick's library is read but has no usable analyze path for it (folder
 * track); -2 = no library of that stick (yet: the stick was just inserted, or it has no export); -3 = the
 * same, while a library is being read.
 * Not from the audio or draw thread: it reads the stick. */
int xrr_browse_anlz(const char *source, char *out, size_t cap)
{
    int rc = -1, pending = 0;
    char dir[sizeof g_lib[0]->dir];
    if (!source || !out || !cap || g_off) return -1;        /* off: as without this module (the caller searches the index) */
    pthread_mutex_lock(&g_lib_mx);
    for (int i = 0; i < MAX_LIBS && rc; i++) {
        const struct lib *l = g_lib[i];
        if (!l) continue;
        size_t dl = strlen(l->dir);
        if (!dl || strncmp(source, l->dir, dl) || source[dl] != '/') continue;
        const char *rel = source + dl;                       /* "/Contents/..." as in the export */
        for (uint32_t k = 0; k < l->n; k++) {
            if (strcmp(l->pool + l->t[k].path, rel)) continue;
            const char *a = l->pool + l->t[k].anlz;
            if (stick_inside(a, "USBANLZ") && snprintf(out, cap, "%s%s", l->dir, a) < (int)cap) { rc = 0; memcpy(dir, l->dir, sizeof dir); }
            break;
        }
    }
    if (rc) {                                                /* d35: an export on that stick not read yet? */
        int have = 0;
        for (int i = 0; i < MAX_LIBS; i++) {
            const struct lib *l = g_lib[i]; size_t dl = l ? strlen(l->dir) : 0;
            if (dl && !strncmp(source, l->dir, dl) && source[dl] == '/') have = 1;
        }
        for (int j = 0; !have && j < g_nfound; j++) {
            size_t dl = strlen(g_found[j]);
            if (dl && !strncmp(source, g_found[j], dl) && source[dl] == '/') pending = 1;
        }
        /* d39 (d38c run 1: two decks loaded when the stick went in; deck 1's 3-band asked before the
         * first stick scan, got "no library", walked the index for 9.0 s; deck 2 asked later: 18 ms):
         * before the first scan nothing is known yet, so a load under the media root waits too */
        size_t ml = strlen(rrp_media_root());
        if (!have && !g_scanned && ml && !strncmp(source, rrp_media_root(), ml) && source[ml] == '/') pending = 1;
        if (pending && g_reading) pending = 2;
    }
    pthread_mutex_unlock(&g_lib_mx);
    if (!rc) return stick_resolve(dir, "USBANLZ", out, cap); /* reads the stick: not under the lock */
    return pending ? -1 - pending : -1;
}

int xrr_browse_cover(const char *dir, const char *cover, char *out, size_t cap)
{
    if (!stick_inside(cover, "Artwork") || snprintf(out, cap, "%s%s", dir, cover) >= (int)cap) return -1;
    return stick_resolve(dir, "Artwork", out, cap);
}
int xrr_browse_preview(const char *dir, const char *anlz, char *out, size_t cap)
{
    if (!stick_inside(anlz, "USBANLZ") || snprintf(out, cap, "%s%s", dir, anlz) >= (int)cap) return -1;
    return stick_resolve(dir, "USBANLZ", out, cap);
}

int xrr_browse_track(int kind, uint32_t id, char *title, char *artist, size_t cap)
{
    int rc = -1;
    if (kind != 2 && kind != 3) return -1;
    pthread_mutex_lock(&g_lib_mx);
    for (int i = 0; i < MAX_LIBS && rc; i++) {
        const struct lib *l = g_lib[i];
        int k = l && l->kind == kind ? brw_lib_find(l, id) : -1;
        if (k < 0) continue;
        cpy(title, cap, l->pool + l->t[k].title); cpy(artist, cap, l->pool + l->t[k].artist);
        rc = 0;
    }
    pthread_mutex_unlock(&g_lib_mx);
    return rc;
}

/* --------------------------------- module --------------------------------- */
XRR_MAY_LACK(xrr_openlib_sticks);
static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("brw", "xrr-brw");                /* CPU log */
    xrr_thread_io_low();                             /* d30 step 12: the player reads a new stick first */
    xrr_thread_background("BROWSE");                /* d33: library reads only in cpu1's idle time */
    long last_scan = 0;
    for (;;) {
        long now = xrr_now_ms();
        if (!g_off && now - last_scan >= 1000) { rrp_media_scan(&MEDIA); last_scan = xrr_now_ms(); if (xrr_openlib_sticks) xrr_openlib_sticks(1); }
        if (g_off && xrr_openlib_sticks) xrr_openlib_sticks(0);
        if (!g_off) { probe_decks_tick(); probe_ui_tick(); brw_mix_watch(); brw_mix_work(now); brw_up_watch(); brw_tag_deck(); stems_follow(now); }
        rrp_load_tick();                         /* what was asked for before it went off is still finished */
        probe_shot_tick();
        usleep(200 * 1000);
    }
    return NULL;
}

static int browse_init(void)
{
    if (!xrr_cfg_on("browse", 0)) return 0;                  /* d22: only "browse = on" starts it (before, any value did) */
    char m[128];
    if (xrr_cfg("browse_media", m, sizeof m) && m[0] == '/') rrp_media_set_root(m);
    if (xrr_cfg("browse_settle_ms", m, sizeof m)) {          /* bench; digits only (atol would bind to a glibc 2.38 symbol) */
        long v = 0; for (const char *q = m; *q >= '0' && *q <= '9' && v < 100000; q++) v = v * 10 + (*q - '0');
        if (v >= 100 && v <= 60000) rrp_media_set_settle(v);
    }
    pthread_t th; pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    if (pthread_create(&th, &at, worker, NULL) != 0) { xrr_log("BROWSE worker failed"); return -1; }
    brw_keys_init(); probe_keys();
    brw_tag_start();                         /* also for the favourites, which are there with tag_list = stock too */
    g_running = 1;
    xrr_log("BROWSE on: libraries under %s (read only), deck load records, browser state; MODS browser and Screenshot in the MODS menu", rrp_media_root());
    return 0;
}

/* Off: the sticks are not read any more, BROWSE is stock, no Screenshot, no STEMS badge. The libraries
 * stay in RAM; on again, the next scan drops or reads again what changed meanwhile. The menu is the only
 * way here, so the MODS browser is never open when it goes off from there. */
static void browse_live(int on) { g_off = !on; }

const xrr_module xrr_mod_browse = { "browse", 0, browse_init, NULL, 0, browse_live };
