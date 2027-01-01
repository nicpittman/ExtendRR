/* tm_run.c -- ExtendRR: Track Memory: when it reads and writes, and the line when a song loads (see trackmem.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * It reads once: at the first song that loads, or when the page opens; again only if there was no stick then. It writes only after PUSH
 * on Save. Both on a thread of the lowest place that is gone afterwards, both wait until no deck loads, and no file stays open: the
 * stick can be taken out as always.
 *
 * Setting: track_memory = off (as delivered) / on. Off: the stick is not looked at; the page says what it is, and PUSH switches it on.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../browse/browse.h"
#include "../../ask/savelog.h"
#include "../../ask/warn.h"
#include "trackmem.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

XRR_MAY_LACK(xrr_browse_loads);
XRR_MAY_LACK(xrr_browse_track);
XRR_MAY_LACK(xrr_warn_say);
XRR_MAY_LACK(xrr_warn_done);

#define SHOW_MS 9000
#ifndef TM_WAIT_MS
#define TM_WAIT_MS 20000                         /* so long a job waits for a deck that loads; then it goes on: that is no load any more */
#endif
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct tm_set g_set;                      /* g_mx: what is known, with what was changed since */
static int g_st, g_why, g_read, g_busy;          /* g_mx. g_read: the stick's file is in g_set */

int tm_on(void) { return xrr_cfg_on("track_memory", 0) && xrr_mods_on(); }
int tm_state(int *why) { pthread_mutex_lock(&g_mx); int st = g_st; if (why) *why = g_why; pthread_mutex_unlock(&g_mx); return st; }
int tm_unsaved(void) { int n = 0; pthread_mutex_lock(&g_mx); for (int i = 0; i < g_set.n; i++) n += g_set.r[i].changed; pthread_mutex_unlock(&g_mx); return n; }
int tm_get(const char *title, const char *artist, struct tm_rec *o)
{
    pthread_mutex_lock(&g_mx);
    const struct tm_rec *r = tm_find(&g_set, title, artist);
    if (r) *o = *r; else { tm_blank(o, title, artist); o->early = !g_read; }
    pthread_mutex_unlock(&g_mx);
    return r && !tm_is_blank(o);
}
int tm_put(const struct tm_rec *r)
{
    struct tm_rec c = *r; int rc = TM_BUSY_ERR;
    c.changed = 1;                               /* a blank one stays until it is saved: it takes the song out of the file */
    pthread_mutex_lock(&g_mx);
    if (!g_read) c.early = 1; else tm_fill(&c, tm_find(&g_set, c.title, c.artist));              /* the read may have ended in the middle of a change */
    if (g_st != TMS_SAVES && !(rc = tm_set_put(&g_set, &c)) && g_st == TMS_SAVED) g_st = TMS_READY;
    pthread_mutex_unlock(&g_mx);
    return rc;
}

/* ---- the stick ---- */
static void *writer(void *arg)                   /* reads too. The name: Studio runs a thread called writer at once (generate.mjs) */
{
    int save = arg != NULL, rc = TM_NO_FILE, dir; char where[320]; struct tm_set now = { 0 }, was = { 0 }; int changed = 0;
    xrr_thread_tag("trackmem", "xrr-trackmem"); xrr_thread_io_low(); xrr_thread_background("TRACKMEM");
    for (int ms = 0; ms < TM_WAIT_MS && xrr_browse_loads && xrr_browse_loads(); ms += 50) usleep(50000);
    if ((dir = savelog_stick(where, sizeof where)) >= 0) {
        rc = save ? tm_save(dir, &g_set, &now) : tm_load(dir, &now);     /* while it saves tm_put changes nothing: g_set stands still */
        close(dir);
    }
    pthread_mutex_lock(&g_mx);
    if (dir >= 0 && rc >= 0) {
        if (!save) for (int i = 0; i < g_set.n; i++) if (g_set.r[i].changed) { struct tm_rec c = g_set.r[i]; tm_fill(&c, tm_find(&now, c.title, c.artist)); tm_set_put(&now, &c); }     /* changed before it was read: only that, the rest is as it was */
        was = g_set; g_set = now; g_read = 1; changed = now.n;
    }
    g_why = rc; g_st = dir < 0 ? TMS_NO_STICK : rc < 0 ? TMS_FAILED : save ? TMS_SAVED : TMS_READY; g_busy = 0;
    pthread_mutex_unlock(&g_mx);
    tm_free(&was);
    if (dir < 0) xrr_log("TRACKMEM no stick with ExtendRR.txt"); else xrr_log("TRACKMEM %s: %s (%d), %d songs", save ? "saved" : "read", rc < 0 ? "FAILED" : rc == TM_COPY ? "ok, from the last good copy" : rc == TM_PARTS ? "damaged, what could be read" : "ok", rc, changed);
    return NULL;
}
static int begin(int save)                       /* 0 = begun */
{
    pthread_t th; pthread_attr_t at; int was, rc = -1;
    pthread_mutex_lock(&g_mx);
    if (!g_busy) {
        was = g_st; g_busy = 1; g_st = save ? TMS_SAVES : TMS_READS;
        pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 128 * 1024);
        rc = pthread_create(&th, &at, writer, save ? &g_set : NULL);
        pthread_attr_destroy(&at);
        if (rc) { g_busy = 0; g_st = was; xrr_log("TRACKMEM no thread"); }
    }
    pthread_mutex_unlock(&g_mx);
    return rc ? -1 : 0;
}
int tm_begin_save(void) { return begin(1); }
static int is_read(int again)                    /* the stick's notes are here; else it goes and gets them. again: also after a failure */
{
    pthread_mutex_lock(&g_mx); int r = g_read, st = g_st; pthread_mutex_unlock(&g_mx);
    if (!r && (st == TMS_NONE || (again && (st == TMS_NO_STICK || st == TMS_FAILED)))) begin(0);
    return r;
}
void tm_need(void) { is_read(1); }               /* the page opens */

/* ---- the decks ---- */
static uint32_t loaded(int d, int *kind)         /* the id of the song that is there, 0 = none */
{
    uint32_t st = 0, id = 0;
    return !rrp_deck_rec(d, &st, kind, &id) && st == 18 ? id : 0;
}
int tm_song(int d, char *title, char *artist, size_t n)
{
    int kind = 0; uint32_t id = loaded(d, &kind);
    title[0] = artist[0] = 0;
    return !id ? 0 : xrr_browse_track && !xrr_browse_track(kind, id, title, artist, n) && title[0] ? 1 : -1;
}
struct fill { size_t before; int full; };        /* how long it was without the last one */
static void part(char *o, size_t n, struct fill *f, const char *fmt, const char *x)     /* one more; if it has no room " ..." says that there is more */
{
    char t[180]; size_t k = strlen(o); int w = snprintf(t, sizeof t, fmt, x);
    if (f->full) return;
    if (k + (k ? 2 : 0) + (size_t)w + 1 > n) { if (k + 5 > n) k = f->before; snprintf(o + k, n - k, " ..."); f->full = 1; return; }
    snprintf(o + k, n - k, "%s%s", k ? ", " : "", t); f->before = k;
}
void tm_says(const struct tm_rec *r, char *w, size_t nw, char *p, size_t np)
{
    char t[24], with[128]; int k = snprintf(w, nw, "SONG NOTES"); struct fill full = { 0, 0 };
    if (r->stars) k += snprintf(w + k, nw - (size_t)k, ", %d OF 5", r->stars);
    if (r->trim != TM_NO_TRIM) snprintf(w + k, nw - (size_t)k, r->trim ? ", TRIM %+d" : ", TRIM 0", r->trim);
    p[0] = 0;
    for (int i = 0; i < 4; i++) if (r->words >> i & 1) part(p, np, &full, "%s", tm_word[i]);
    snprintf(t, sizeof t, "%d:%02d", r->vocal / 60, r->vocal % 60); if (r->vocal >= 0) part(p, np, &full, "vocal at %s", t);
    snprintf(t, sizeof t, "%d:%02d", r->out / 60, r->out % 60); if (r->out >= 0) part(p, np, &full, "mix out at %s", t);
    if (r->with[0]) {                            /* the title alone, and cut if it has to be */
        snprintf(with, sizeof with, "%s", r->with); char *c = strrchr(with, ','); if (c && c > with) *c = 0;
        size_t room = np > strlen(p) + 24 ? np - strlen(p) - 24 : 0, n = strlen(with);
        if (n > room && room >= 8) { n = room; while (n && ((unsigned char)with[n] & 0xc0) == 0x80) n--; with[n] = 0; }
        part(p, np, &full, "great with %s", with);
    }
    for (int i = 4; i < TM_WORDS; i++) if (r->words >> i & 1) part(p, np, &full, "%s", tm_word[i]);
    if (p[0] >= 'a' && p[0] <= 'z') p[0] = (char)(p[0] - 32);
}
static void trackmem_poll(void)                  /* every 250 ms */
{
    static struct { uint32_t id; int kind, asked; long at; } D[2]; static int told;
    if (!tm_on()) return;
    for (int d = 0; d < 2; d++) {
        int kind = 0; uint32_t id = loaded(d, &kind); char t[128], a[128], w[29], p[63]; struct tm_rec r; long now = xrr_now_ms();
        if (id != D[d].id || kind != D[d].kind) {
            if (D[d].id && xrr_warn_done) xrr_warn_done(d ? "notes2" : "notes1");       /* the old song's */
            D[d].id = id; D[d].kind = kind; D[d].asked = id != 0; D[d].at = now;
            if (id) is_read(1);
        }
        if (!D[d].asked) continue;
        if (now - D[d].at > 30000) { D[d].asked = 0; continue; }        /* too late: nobody loads now */
        if (!is_read(0) || tm_song(d, t, a, sizeof t) != 1) continue;   /* not yet */
        D[d].asked = 0;
        if (!tm_get(t, a, &r)) continue;
        tm_says(&r, w, sizeof w, p, sizeof p);
        struct xrr_warn say = { d ? "notes2" : "notes1", XRR_WARN_INFO, d + 1, w, p[0] ? p : NULL, SHOW_MS };
        int shown = xrr_warn_say && xrr_warn_say(&say);
        static unsigned shows; if (shown && ++shows <= 20) xrr_log("TRACKMEM shows the notes of deck %d", d + 1);
        if (!shown && !told) { told = 1; xrr_log("TRACKMEM the notes do not show: warnings = off, or not in this build. The page has them"); }
    }
}
static int trackmem_init(void) { return 0; }
static void trackmem_live(int on) { if (!on && xrr_warn_done) { xrr_warn_done("notes1"); xrr_warn_done("notes2"); } }
const xrr_module xrr_mod_trackmem = { "track_memory", 0, trackmem_init, trackmem_poll, 1, trackmem_live };
