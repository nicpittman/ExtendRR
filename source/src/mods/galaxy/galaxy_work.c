/* galaxy_work.c -- ExtendRR: GALAXY, its own thread: it copies the library, reads the waveforms and makes the maps (galaxy_in.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * There are two maps. The menu draws one of them, the thread makes the other one and hands it over whole, so neither waits for the other: the
 * lock is held for a few copied words. The thread runs only in idle time, starts when GALAXY is opened and ends when it was left for
 * LEFT_MS; then everything is given back but what the waveforms said (twelve bytes a song).
 *
 * A waveform is read only when SOUND or the colour ENERGY asks for it, one file at a time, those that follow best first, and never while a
 * deck loads or an extra deck's neighbour needs the stick. Nothing is written anywhere.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../../core/xrr.h"
#include "../../platform/meminfo.h"
#include "../browse/browse.h"
#include "../browse/browse_more.h"
#include "../browse/letters.h"
#include "../browse/preview.h"
#include "../decks/xd_need.h"
#include "../setlist/history.h"
#include "galaxy_in.h"

#define LEFT_MS  5000                            /* not on the screen for so long: all of it goes */
#define KEEP_MB  80                              /* so much stays free for the player, or there is no map */
#define KNOWN    12000                           /* waveforms that stay known although the map that is wanted now does not have their songs */
#define NEWS_MS  4000                            /* while waveforms are read: a new map no sooner than this, and only when half as many more are known */
#define PACE_MS  20

struct maps { gal_world w[2]; gal_back back; };
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;     /* the next ones */
static struct { gal_quest q; long seen; int asked, runs, front, ready, state; struct maps *m; } G = { .front = -1, .ready = -1 };

static int same(const gal_quest *a, const gal_quest *b)
{
    const struct brw_ref *x = &a->plays, *y = &b->plays;
    return gal_same(&a->of, &b->of) && a->by == b->by && a->colour == b->colour && a->look == b->look && a->heard == b->heard
        && x->deck == y->deck && x->id == y->id && x->kind == y->kind && !memcmp(&x->m, &y->m, sizeof x->m) && !strcmp(x->genre, y->genre);
}

/* what is shown may be a list of songs that was written down: whoever has it counts, under g_mx or not */
static struct gal_set *keep(struct gal_set *s) { if (s) __atomic_add_fetch(&s->refs, 1, __ATOMIC_ACQ_REL); return s; }
void xrr_gal_set_drop(struct gal_set *s) { if (s && !__atomic_sub_fetch(&s->refs, 1, __ATOMIC_ACQ_REL)) free(s); }
struct gal_set *xrr_gal_set(const struct gal_who *of, uint32_t n)            /* menu thread */
{
    static unsigned nr; struct gal_set *s = malloc(sizeof *s + n * sizeof *of);
    if (!s) return NULL;
    if (!++nr) nr = 1;
    s->refs = 1; s->nr = nr; s->n = n;
    if (n) memcpy(s->of, of, n * sizeof *of);
    return s;
}

/* --------------------------------- waveforms ------------------------------- */
struct sound { uint32_t id; uint16_t raw[2], what; uint8_t is, src; };       /* what: some of pick_song.what, another stick in this slot may have other songs with these numbers; is: SND_ */
static struct { struct sound *s; uint32_t n, of, read, at; struct gal_scope for_; unsigned lib; uint32_t news; long told; } W;       /* by number and stick; the thread's own. of, read: songs of the map, and those of them that are known; for_, lib: which map that is; at: how far in the order; news: since the last map */

static uint32_t g_read;                          /* W.read, for the menu */
uint32_t gal_read(void) { return __atomic_load_n(&g_read, __ATOMIC_RELAXED); }
static int sounds_for(gal_world *w)              /* the table for these songs. What is known already stays, also of songs that are not on this map: the next one may have them. 0 = no memory */
{
    gal *g = &w->g; struct sound *s = NULL; uint32_t n = 0, read = 0;
    for (uint32_t i = 0; i < g->n; i++) g->a[i] = (gal_key){ g->song[i].id, i };
    gal_sort(g->a, g->n);                        /* equal numbers by their place: USB1's songs come first */
    for (int put = 0; put < 2; put++) {
        uint32_t i = 0, k = 0, others = 0; n = read = 0;
        while (i < g->n || k < W.n) {
            const uint32_t p = i < g->n ? g->a[i].i : 0; const gal_song *q = i < g->n ? &g->song[p] : NULL; const struct sound *o = k < W.n ? &W.s[k] : NULL;
            const int d = !q ? 1 : !o ? -1 : q->id != o->id ? q->id < o->id ? -1 : 1 : (int)q->src - (int)o->src;
            if (d > 0) { k++; if (o->is == SND_NONE || others == KNOWN) continue; others++; if (put) s[n] = *o; n++; continue; }
            struct sound x = { .id = q->id, .src = q->src, .what = (uint16_t)g->lib.song[p].what };
            if (!d) { if (o->what == x.what) x = *o; k++; }
            read += x.is != SND_NONE; if (put) s[n] = x;
            n++; i++;
        }
        if (!put && !(s = malloc((n + 1) * sizeof *s))) return 0;
    }
    free(W.s); W.s = s; W.n = n; W.of = g->n; W.read = read; W.at = 0; W.for_ = w->q.of; W.lib = w->lib;
    return 1;
}
static struct sound *sound_of(const gal_song *q)
{
    uint32_t a = 0, b = W.n;
    while (a < b) { const uint32_t m = (a + b) / 2; if (W.s[m].id != q->id ? W.s[m].id < q->id : W.s[m].src < q->src) a = m + 1; else b = m; }
    return a < W.n && W.s[a].id == q->id && W.s[a].src == q->src ? &W.s[a] : NULL;
}
static uint32_t be(const uint8_t *b) { return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]; }
#define BANDS 1200
static uint32_t bands(const char *file, uint8_t *to)         /* PWV6 of ANLZ0000.2EX: how many columns of low, mid, high; 0 = it has none */
{
    uint8_t h[20]; uint32_t n = 0; const int fd = open(file, O_RDONLY | O_NONBLOCK);
    if (fd < 0) return 0;
    if (pread(fd, h, 12, 0) == 12 && !memcmp(h, "PMAI", 4)) {
        uint32_t at = be(h + 4);
        for (int k = 0; k < 32 && at >= 12 && at < 8u << 20 && pread(fd, h, sizeof h, (off_t)at) == (ssize_t)sizeof h; k++) {
            const uint32_t head = be(h + 4), len = be(h + 8);
            if (head < 12 || len < head || len > 8u << 20) break;
            if (!memcmp(h, "PWV6", 4)) {
                n = be(h + 16);
                if (head < 20 || be(h + 12) != 3 || !n || n > BANDS || (len - head) / 3 < n || pread(fd, to, n * 3, (off_t)(at + head)) != (ssize_t)(n * 3)) n = 0;
                break;
            }
            at += len;
        }
    }
    close(fd);
    return n;
}
static void read_one(struct sound *s)
{
    static char dir[512], anlz[256], file[1024]; static uint8_t e[BANDS * 3]; size_t n = 0; uint32_t c;
    anlz[0] = 0;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(s->src); const int ti = l ? brw_lib_find(l, s->id) : -1;
    if (ti >= 0) { snprintf(dir, sizeof dir, "%s", l->dir); snprintf(anlz, sizeof anlz, "%s", l->pool + l->t[ti].anlz); }
    pthread_mutex_unlock(&g_lib_mx);
    s->is = SND_HAS_NONE;
    if (!anlz[0] || xrr_browse_preview(dir, anlz, file, sizeof file)) return;
    n = strlen(file);
    if (n > 4 && file[n - 4] == '.') {
        char was[4]; memcpy(was, file + n - 3, 3);
        memcpy(file + n - 3, "2EX", 3); c = bands(file, e); memcpy(file + n - 3, was, 3);
        if (c) { gal_sound_bands(e, c, s->raw); s->is = SND_BANDS; return; }
    }
    if (!preview_read(file, e)) { gal_sound_level(e, PREVIEW_W, s->raw); s->is = SND_LEVEL; }
}
static int wants_sound(const gal_quest *q) { return q->by == GAL_SOUND || q->colour == GAL_ENERGY; }
static void read_next(const gal_world *w)
{
    if (xrr_browse_loads() || xd_decks_need()) return;       /* the stick is the player's now */
    const gal *g = &w->g; struct sound *s = NULL;
    for (; W.at < 2 * g->n && !s; W.at++) {      /* in the order of the knob, then all the others */
        const uint32_t i = W.at < g->n ? W.at < g->orders ? g->order[W.at] : g->n : W.at - g->n;
        if (i < g->n && (s = sound_of(&g->song[i])) && s->is != SND_NONE) s = NULL;
    }
    if (s) { read_one(s); W.read++; W.news++; }
    if (W.news && (W.at >= 2 * g->n || W.read == W.of)) W.told = 0;           /* the last one: now */
    __atomic_store_n(&g_read, W.read, __ATOMIC_RELAXED);
}

/* ---------------------------------- one map -------------------------------- */
static void tonight(gal_world *w)                /* what was played since power on, from either stick */
{
    struct xrr_played *h = malloc(HIST_MAX * sizeof *h); gal *g = &w->g; const int n = h ? xrr_history(h, HIST_MAX) : 0; int last = -1;
    w->routes = 0;
    for (uint32_t i = 0; i < g->n; i++) g->lib.song[i].used = 0;
    for (int k = n; k-- > 0; ) {
        int at = h[k].kind ? gal_find(g, h[k].kind, h[k].id) : -1; const uint32_t what = at < 0 ? pick_what(h[k].title, h[k].artist) : g->lib.song[at].what;
        for (uint32_t i = 0; what && i < g->n; i++) if (g->lib.song[i].what == what) { g->lib.song[i].used = 1; if (at < 0) at = (int)i; }
        if (at < 0 || at == last) continue;
        if (w->routes == GAL_ROUTE) memmove(w->route, w->route + 1, (size_t)--w->routes * sizeof *w->route);
        w->route[w->routes++] = last = at;
    }
    free(h);
}
static void centre(gal_world *w)
{
    const struct brw_ref *r = &w->q.plays; uint32_t what = 0; char family[PICK_NAME] = "";
    if (r->deck < 0) { gal_centre(&w->g, 0, 0, 0, "", NULL); return; }
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = r->kind ? brw_lib_of(r->kind) : NULL; const int ti = l ? brw_lib_find(l, r->id) : -1;
    if (ti >= 0) what = pick_what(l->pool + l->t[ti].title, l->pool + l->t[ti].artist);
    pthread_mutex_unlock(&g_lib_mx);
    pick_genre(r->genre, family);
    gal_centre(&w->g, r->kind, r->kind ? r->id : 0, what, family, &r->m);
}
static int mem_left(void)                        /* MB, -1 = cannot tell */
{
    char b[1024]; const int fd = open("/proc/meminfo", O_RDONLY | O_CLOEXEC); if (fd < 0) return -1;
    const ssize_t n = read(fd, b, sizeof b - 1); close(fd); if (n <= 0) return -1;
    b[n] = 0; return strstr(b, "MemFree:") ? (int)rrp_mem_left_mb(b, NULL) : -1;
}
static int make(gal_world *w, const gal_quest *q, unsigned nr)               /* GW_ */
{
    const long t0 = xrr_now_ms(); const unsigned gen = __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE);
    if (!w->g.n || w->lib != gen || !gal_same(&w->q.of, &q->of)) {
        gal_free(&w->g); w->q = *q; w->drawn = 0;
        const int left = mem_left(); if (left >= 0 && left < KEEP_MB) return GW_ROOM;        /* another level may have more songs than the last one, two sticks twice as many */
        const int r = gal_copy(&w->g, &q->of, &w->lib);
        if (r != GW_READY) { gal_free(&w->g); return r; }
    }
    /* only another song plays: the songs lie where they lie, and space looks as it did. Land is lit by what follows */
    const int stars = q->look == GAL_STARS, rows = q->look == GAL_ROWS, lies = w->drawn && w->q.by == q->by && w->q.look == q->look && w->heard == W.read, paints = !lies || !stars || w->q.colour != q->colour;
    w->q = *q; w->nr = nr;
    if ((!W.s || W.lib != w->lib || !gal_same(&W.for_, &q->of)) && !sounds_for(w)) return GW_ROOM;
    gal *g = &w->g; uint32_t *rgb = malloc((g->n + 1) * sizeof *rgb), lost = 0; int ok = 1;
    if (!rgb) return GW_ROOM;
    w->drawn = 0;
    if (!lies) {
        for (int again = 0; again < 2; again++, lost = 0) {  /* never yet: the table is made for these songs */
            for (uint32_t i = 0; i < g->n; i++) { const struct sound *s = sound_of(&g->song[i]); if (!s) { lost++; continue; } g->song[i].sound = s->is; g->song[i].raw[0] = s->raw[0]; g->song[i].raw[1] = s->raw[1]; }
            if (!lost || !sounds_for(w)) break;
        }
        gal_ranks(g);
        gal_map(g, q->by, q->look);
        w->heard = W.read;
    }
    tonight(w); centre(w);
    if (rows) gb_make(&w->rows, g, q->by == GAL_FOLDERS && q->of.what != GS_SONGS && g->song[0].kid && (!q->of.src || g->kid[g->song[0].kid - 1].folder));      /* a single folder, or stick, that has all songs is a row: PUSH leads to what is in it */
    else ok = gal_levels(g);
    if (ok && paints && stars) { gal_mist(g, q->colour, rgb); ok = gal_space_make(&w->space, g, rgb); }
    else if (ok && paints && !rows) { gal_colours(g, q->colour, rgb); ok = gal_land_shape(&w->land, g) && gal_land_tint(&w->land, g, rgb, q->colour == GAL_FIT); }
    free(rgb);
    w->drawn = ok; w->read = W.read; w->of = g->n; W.at = 0; W.news = 0; W.told = xrr_now_ms();
    if (ok) xrr_log("GALAXY %s, colour %s%s: %u songs in %d groups of %s, %u waveforms known, %u KB, %ld ms", gal_by_name[q->by], gal_colour_name[q->colour], lies ? ", as it lay" : "", (unsigned)g->n, g->isles, !q->of.src ? "USB1 and USB2" : q->of.src == 3 ? "USB2" : "USB1", (unsigned)W.read, (unsigned)(gal_size(g) >> 10), xrr_now_ms() - t0);
    return ok ? GW_READY : GW_ROOM;
}

static void gone(struct maps *m) { if (m) { gal_free(&m->w[0].g); gal_free(&m->w[1].g); free(m); } }
static int g_last = -1;                          /* the map made last */
static void next(struct maps *m, const gal_quest *q)         /* a map if another one is wanted, else a waveform */
{
    static unsigned made; const long now = xrr_now_ms(); const gal_world *w = g_last >= 0 ? &m->w[g_last] : NULL;
    if (w && same(&w->q, q) && w->lib == __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE) && !(W.news && now - W.told > NEWS_MS && (!W.told || W.news >= (W.read - W.news) / 2) && wants_sound(q))) {
        if (w->g.n && wants_sound(q)) read_next(w);
        return;
    }
    pthread_mutex_lock(&g_mx); const int b = G.front == 0; G.ready = -1; pthread_mutex_unlock(&g_mx);        /* the one that the menu does not have. It may be there, not taken yet */
    const int r = make(&m->w[b], q, ++made);
    if (r == GW_WAIT) return;
    g_last = b; m->w[b].q = *q;                  /* also when there is nothing: not again before something changes */
    pthread_mutex_lock(&g_mx); if (gal_same(&G.q.of, &q->of)) G.state = r; if (r == GW_READY) G.ready = b; pthread_mutex_unlock(&g_mx);
}
static int turn(void)                            /* one step; 0 = the thread ends */
{
    gal_quest q; const long now = xrr_now_ms(); struct maps *m;
    pthread_mutex_lock(&g_mx);
    if (now - G.seen > LEFT_MS) {
        struct gal_set *was = G.q.of.set;
        m = G.m; G.m = NULL; G.front = G.ready = -1; G.state = GW_WAIT; G.runs = 0; G.q.of.set = NULL;
        pthread_mutex_unlock(&g_mx);
        gone(m); xrr_gal_set_drop(was); g_last = -1; xrr_log("GALAXY left: its memory is free again");
        return 0;
    }
    q = G.q; m = G.m; keep(q.of.set);            /* the menu may want something else before this is done */
    pthread_mutex_unlock(&g_mx);
    if (!m) {
        const int left = mem_left();
        if (left < 0 || left >= KEEP_MB + 4) m = calloc(1, sizeof *m);       /* two maps of 5,000 songs and the picture are 3 MB */
        pthread_mutex_lock(&g_mx); G.m = m; if (!m) G.state = GW_ROOM; pthread_mutex_unlock(&g_mx);
        if (!m) xrr_log("GALAXY no memory: %d MB are left", left);
    }
    if (m) next(m, &q);
    if (m && q.look == GAL_ROWS) gal_once_look();
    xrr_gal_set_drop(q.of.set);
    return 1;
}
static void *galaxy_worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("gal", "xrr-gal");
    xrr_thread_io_low();
    xrr_thread_background("GALAXY");             /* only in cpu1's idle time */
    while (turn()) {
        usleep(PACE_MS * 1000);
    }
    return NULL;
}

/* -------------------------------- for the menu ----------------------------- */
int gal_ask(const gal_quest *q, gal_back **b, const gal_world **w)
{
    int start, r; pthread_t th; pthread_attr_t at;
    pthread_mutex_lock(&g_mx);
    struct gal_set *const was = G.q.of.set; keep(q->of.set);
    if (!gal_same(&G.q.of, &q->of)) G.state = GW_WAIT;       /* what came of the last one says nothing about this one */
    G.q = *q; G.seen = xrr_now_ms();
    if (G.ready >= 0) { G.front = G.ready; G.ready = -1; }
    *b = G.m ? &G.m->back : NULL; *w = G.front >= 0 ? &G.m->w[G.front] : NULL;
    r = G.state; start = !G.runs; G.runs = 1;
    pthread_mutex_unlock(&g_mx);
    xrr_gal_set_drop(was);
    if (start) {
        pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        if (pthread_create(&th, &at, galaxy_worker, NULL)) { pthread_mutex_lock(&g_mx); G.runs = 0; G.state = r = GW_ROOM; pthread_mutex_unlock(&g_mx); }
        pthread_attr_destroy(&at);
    }
    return r;
}
int gal_touch(void)
{
    pthread_mutex_lock(&g_mx);
    const int is = G.front >= 0; if (is) G.seen = xrr_now_ms();
    pthread_mutex_unlock(&g_mx);
    return is;
}
