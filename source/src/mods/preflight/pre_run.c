/* pre_run.c -- ExtendRR: Set Preflight, the thread that looks through the songs.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * It only reads. Every file is opened for reading alone, without following a link, and read 4 KB at a time with a rest after each,
 * on a thread with the lowest place at the processor and at the stick. It waits while a deck loads, while a deck plays from the
 * stick it looks at, and while the player records; and a second longer, so that it is never in the way when somebody cues. USB STOP
 * ends it, and its file is closed with the read that is under way.
 * The songs come from browse.c's library, by their number, one at a time: that library is held only while one is copied out.
 *
 * A stick that does not answer keeps this thread and nobody else: after DEAD_MS the result says so, and the thread ends whenever
 * its read comes back. Two of them may hang like that, then a new check is refused.
 *
 * Under g_mx: which run counts, its state and what it found. Nobody holds it while something is read.
 */
#include "../../platform/decks.h"
#include "../browse/library.h"
#include "../../platform/input.h"
#include "preflight.h"
#include "../../ask/dc_line.h"
#include "../setlist/setlist.h"
#include <dirent.h>
#include <errno.h>

#ifndef CALM_MS                                  /* the tests have no time to rest */
#define REST_US   2000                           /* before each read: the player goes first */
#define CALM_MS   1000                           /* so long after a deck stopped */
#define SILENT_MS 5000
#define DEAD_MS   30000
#endif
#define ERRORS    3                              /* read errors, then it is enough: each can take half a minute */
#define THREADS   2
#define STEP      (64 * 1024)                    /* for the speed: as the decks read */
#define PLACES    4                              /* measured with so many songs, from all over the list, ... */
#define EACH      (1024 * 1024)                  /* ... so much of each */
#define LEAST     (256 * 1024)                   /* less than this says nothing */
#ifndef O_NOATIME
#define O_NOATIME 0
#endif
#ifndef O_DIRECT
#define O_DIRECT 0
#endif
XRR_MAY_LACK(xrr_set_clock);       /* setlist/setlist.h: does it record? */

struct pick { uint32_t id, hash, twin; uint16_t secs; };         /* twin: the one before it that is the same song, from 1; 0 = none */
struct run {
    struct pre_state s;
    int stop, ended, dropped;                    /* stop: nobody wants it any more; whoever of the two comes last frees it */
    long io, began, waited;                      /* io: since when a read is under way, 0 = none */
    struct pick *p; uint32_t lib_n; int errors, flac;
    char dir[512], lib[512];
    struct pre_hit *hit; uint16_t order[PRE_HITS];
    /* the thread's own */
    int fd, io_errno, worst, was[2]; long all, spent;
    struct { char path[1024], anlz[1024], title[256], artist[256], key[16]; uint32_t bpm; uint16_t secs; } g;
    char file[1600]; struct pre_src src;
};
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct run *g_run;
static int g_threads;

#define STOP(r) __atomic_load_n(&(r)->stop, __ATOMIC_ACQUIRE)
static void io(struct run *r, int on) { long t = on ? xrr_now_ms() : 0; __atomic_store_n(&r->io, on && !t ? 1 : t, __ATOMIC_RELEASE); }
#ifndef PRE_CLOCK_US
static long PRE_CLOCK_US(void)                   /* starts anew every 1000 s; clock_gettime by hand for glibc 2.13 */
{
    struct { int32_t sec, nsec; } t = { 0, 0 };
    syscall(263, 1 /* CLOCK_MONOTONIC */, &t);
    return (long)(t.sec % 1000) * 1000000 + t.nsec / 1000;
}
#endif

/* ---- never in the way ---- */
static int busy(struct run *r)
{
    uint32_t st, id, a, b, c, seen; int kind; struct rrp_transport t; struct xdeck x;
    int first = PWAIT_NO;
    for (int d = 2; d < decks_now(); d++) if (xdeck_now(d, &x) && x.reads) return PWAIT_LOAD;          /* once it is all in memory it needs no stick */
    for (int d = 0; d < 2; d++) {
        if (rrp_deck_rec(d, &st, &kind, &id)) continue;
        if (st == 7) return PWAIT_LOAD;
        if (st != 18 || kind != r->s.kind) { r->was[d] = 0; continue; }
        int rc = rrp_deck_transport(d, &t, &seen);
        if (rc != RRP_TR_MOVING) r->was[d] = rc ? 1 : t.playing;         /* cannot be told: it may play */
        if (r->was[d] && !first) first = PWAIT_DECK1 + d;
    }
    if (!first && xrr_set_clock && xrr_set_clock(&a, &b, &c) & XRR_SET_REC) first = PWAIT_REC;
    return first;
}
static void waits(struct run *r, int what)
{
    pthread_mutex_lock(&g_mx);
    if (r->s.wait != what) { r->s.wait = what; r->s.news++; }
    pthread_mutex_unlock(&g_mx);
}
static int gate(struct run *r)                   /* before every read. 0 = go on, -1 = stop */
{
    long calm = 0; int w, held = 0;
    usleep(REST_US);
    while (!STOP(r) && ((w = busy(r)) || calm)) {
        long now = xrr_now_ms();
        if (w) { waits(r, w); calm = now + CALM_MS; } else if (now >= calm) break;
        held = 1;
        usleep(50 * 1000);
        pthread_mutex_lock(&g_mx); r->waited += xrr_now_ms() - now; pthread_mutex_unlock(&g_mx);
    }
    if (held) waits(r, PWAIT_NO);
    return STOP(r) ? -1 : 0;
}

/* ---- files ---- */
static int block(void *u, int64_t at, uint8_t *b, int n)
{
    struct run *r = u;
    for (int have = 0; have < n;) {
        if (gate(r)) return -1;
        errno = 0; io(r, 1);
        ssize_t k = pread(r->fd, b + have, (size_t)(n - have), (off_t)(at + have));
        int e = errno;
        io(r, 0);
        if (k < 0 && e == EINTR) continue;
        if (k <= 0) { r->io_errno = k ? e : 0; return -1; }
        have += (int)k;
    }
    return 0;
}
static int there(struct run *r)                  /* the stick is still in: its library is */
{
    struct rrp_fst st;
    io(r, 1);
    int ok = !rrp_file_stat(r->lib, &st);
    io(r, 0);
    return ok;
}
/* A name on the stick may have its accents in another code than the library: then they count as "some letters there" */
#define ODD(c) ((unsigned char)(c) >= 0x80)
static int alike(const char *want, const char *is)
{
    while (*want && *is) {
        if (ODD(*want)) {
            if (!ODD(*is) && *is != '?' && *is != '_') return 0;
            while (ODD(*want)) want++;
            while (ODD(*is) || *is == '?' || *is == '_') is++;
        } else if (strncasecmp(want++, is++, 1)) return 0;
    }
    return !*want && !*is;
}
static int look_for(struct run *r, const char *path)         /* 1 = r->file is it after all */
{
    size_t n = strlen(r->dir); int odd = 0;
    for (const char *p = path; *p; p++) odd |= ODD(*p);
    if (!odd) return 0;
    memcpy(r->file, r->dir, n + 1);
    while (*path) {
        char part[256]; size_t k; struct dirent *e = NULL; int hit = 0;
        while (*path == '/') path++;
        k = strcspn(path, "/");
        if (!k) break;
        if (k >= sizeof part || gate(r)) return 0;
        memcpy(part, path, k); part[k] = 0; path += k;
        io(r, 1);
        DIR *d = opendir(r->file);
        while (d && !hit && (e = readdir(d))) if (alike(part, e->d_name)) { hit = 1; snprintf(part, sizeof part, "%s", e->d_name); }
        if (d) closedir(d);
        io(r, 0);
        if (!hit || n + strlen(part) + 2 > sizeof r->file) return 0;
        n += (size_t)snprintf(r->file + n, sizeof r->file - n, "/%s", part);
    }
    return 1;
}
static int open_(struct run *r, const char *path)            /* that file of the stick into r->src. 0, or the errno; -1 = not a file; -2 = stop */
{
    struct rrp_fst st; int e, flags = O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC;
    if (path[0] != '/') return ENOENT;
    for (const char *p = path; (p = strstr(p, "/..")); p += 3) if (!p[3] || p[3] == '/') return -1;      /* it stays on its stick */
    snprintf(r->file, sizeof r->file, "%s%s", r->dir, path);
    for (int again = 0; ; again = 1) {
        if (gate(r)) return -2;
        errno = 0; io(r, 1);
        e = rrp_file_stat(r->file, &st) ? errno ? errno : -1 : 0;
        if (!e) {
            r->fd = open(r->file, flags | O_NOATIME);        /* not even the time it was read is written, where the system has that */
            if (r->fd < 0 && (errno == EPERM || errno == EINVAL)) r->fd = open(r->file, flags);
            e = r->fd < 0 ? errno : 0;
        }
        io(r, 0);
        if (e != ENOENT || again || !look_for(r, path)) break;
    }
    if (!e) { r->io_errno = 0; pre_src_new(&r->src, st.size, block, r); }
    return e;
}
static void close_(struct run *r) { io(r, 1); close(r->fd); io(r, 0); r->fd = -1; }

/* ---- what was found ---- */
static int rank(int rule) { return (PL_STOP - pre_rules[rule].level) * 64 + rule; }
static void found(struct run *r, uint32_t nr, int rule, const char *why)
{
    pthread_mutex_lock(&g_mx);
    if (r->s.st == PS_RUNS) {
        int at = r->s.hits;
        r->s.by[rule]++; r->s.word = pre_verdict(r->s.by); r->s.news++;
        if (at == PRE_HITS) {                    /* the least important one goes, the last of them */
            at = 0;
            for (int i = 1; i < PRE_HITS; i++) if (rank(r->hit[i].rule) >= rank(r->hit[at].rule)) at = i;
            if (rank(r->hit[at].rule) <= rank(rule)) at = -1;
        } else r->s.hits++;
        if (at >= 0) {
            struct pre_hit *h = &r->hit[at]; const char *f = nr ? r->g.path : ""; size_t n = strlen(f);
            memset(h, 0, sizeof *h);
            h->rule = (uint8_t)rule; h->nr = nr; h->id = nr ? r->p[nr - 1].id : 0;
            snprintf(h->title, sizeof h->title, "%.*s", (int)sizeof h->title - 1, nr ? r->g.title : ""); snprintf(h->artist, sizeof h->artist, "%.*s", (int)sizeof h->artist - 1, nr ? r->g.artist : "");
            snprintf(h->why, sizeof h->why, "%s", why);
            snprintf(h->file, sizeof h->file, "%s%s", n >= sizeof h->file ? "..." : "", n >= sizeof h->file ? f + n - (sizeof h->file - 4) : f);
        }
    }
    pthread_mutex_unlock(&g_mx);
}
static void done(struct run *r, int st)
{
    pthread_mutex_lock(&g_mx);
    if (r->s.st == PS_RUNS) {
        for (int i = 0; i < r->s.hits; i++) {    /* worst first, else as in the list */
            int j = i, me = rank(r->hit[i].rule);
            for (; j > 0; j--) { const struct pre_hit *h = &r->hit[r->order[j - 1]]; if (rank(h->rule) < me || (rank(h->rule) == me && h->nr <= r->hit[i].nr)) break; r->order[j] = r->order[j - 1]; }
            r->order[j] = (uint16_t)i;
        }
        r->s.ms = xrr_now_ms() - r->began - r->waited;
        r->s.wait = PWAIT_NO; r->s.st = st; r->s.news++;
    }
    pthread_mutex_unlock(&g_mx);
}

/* ---- one song ---- */
static int take(struct run *r, uint32_t i)       /* the song out of the library. 0; 1 = it is not in there any more; -1 = the library is gone */
{
    int rc = -1, ti;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(r->s.kind);
    if (l && l->n == r->lib_n && !strcmp(l->dir, r->dir)) {
        rc = 1;
        if ((ti = brw_lib_find(l, r->p[i].id)) >= 0) {
            const struct trk *t = &l->t[ti];
#define COPY(f) snprintf(r->g.f, sizeof r->g.f, "%s", l->pool + t->f)
            COPY(path); COPY(anlz); COPY(title); COPY(artist); COPY(key);
            r->g.bpm = t->bpm_x100; r->g.secs = t->secs; rc = 0;
        }
    }
    pthread_mutex_unlock(&g_lib_mx);
    return rc;
}
static void speed(struct run *r)                 /* a piece of r->file, past the memory the system keeps files in */
{
    uint8_t *mem = malloc(STEP + 4096), *b = mem ? mem + (4096 - ((uintptr_t)mem & 4095)) % 4096 : NULL;
    int flags = O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, fd = b ? open(r->file, flags | O_DIRECT) : -1; long got = 0;
    if (b && fd < 0) { fd = open(r->file, flags); if (fd >= 0) posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED); }
    while (fd >= 0 && got < EACH && !gate(r)) {
        io(r, 1);
        long us = PRE_CLOCK_US();
        ssize_t n = read(fd, b, STEP);
        us = PRE_CLOCK_US() - us;
        io(r, 0);
        if (n <= 0) break;
        got += n;
        if (us <= 0 || busy(r)) continue;        /* somebody else read too: that says nothing */
        r->all += n; r->spent += us;
        if (us / 1000 > r->worst) r->worst = (int)(us / 1000);
    }
    if (fd >= 0) close(fd);
    free(mem);
    if (r->all < LEAST) return;
    pthread_mutex_lock(&g_mx);
    r->s.mb10 = (int)(r->all * 10ll * 1000 / 1024 * 1000 / 1024 / r->spent); r->s.worst_ms = r->worst;
    if (r->s.mb10 < 1) r->s.mb10 = 1;
    r->s.news++;
    pthread_mutex_unlock(&g_mx);
}
static int trouble(struct run *r, uint32_t nr, int e)        /* the stick itself. 0 = no, 1 = yes, and noted; -1 = it was taken out */
{
    if ((e == ENOENT || e == EIO || e == ENXIO || e == ENODEV || e == ESTALE) && !there(r)) return -1;
    if (e != EIO && e != ENXIO && e != ENODEV) return 0;
    found(r, nr, PR_READ_ERROR, "While this song's files were read"); r->errors++;
    return 1;
}
static void where(char *o, size_t n, const struct pre_cue *c, uint32_t end)
{
    char a[16], b[16], hot[16];
    if (c->hot) snprintf(hot, sizeof hot, "%s %c", c->loop ? "Hot loop" : "Hot cue", 'A' + c->hot - 1); else snprintf(hot, sizeof hot, "%s", c->loop ? "Saved loop" : "Memory cue");
    pre_time(a, sizeof a, c->ms); pre_time(b, sizeof b, end);
    snprintf(o, n, "%s at %s, the song ends at %s", hot, a, b);
}
static int one(struct run *r, uint32_t i)        /* -1 = the stick was taken out */
{
    struct pre_sound snd = { PR_N, "", 0 }; struct pre_marks m = { 0 }; char why[80] = ""; const uint32_t nr = i + 1; int e, t;
    if (!r->g.path[0]) { snd.rule = PR_MISSING; snprintf(snd.why, sizeof snd.why, "The library has no file name for this song"); }
    else if ((e = open_(r, r->g.path)) == -2) return 0;
    else if (e) {
        if ((t = trouble(r, nr, e))) return t < 0 ? -1 : 0;
        if (e == ENOENT || e == ENOTDIR) snd.rule = PR_MISSING; else if (e != EOVERFLOW && e != EFBIG) snd.rule = PR_NOT_OPENED;       /* over 2 GB: not looked into */
    } else {
        pre_audio(&r->src, r->g.secs, r->flac, &snd);
        close_(r);
        if (STOP(r)) return 0;
        if (r->src.bad) {
            if ((t = trouble(r, nr, r->io_errno))) return t < 0 ? -1 : 0;
            snd.rule = PR_DAMAGED; snprintf(snd.why, sizeof snd.why, "The file cannot be read to the end");
        }
        if (snd.rule == PR_N && r->src.size >= STEP && i % (r->s.n / PLACES + 1) == 0) speed(r);
    }
    if (snd.rule != PR_N) {                      /* once it is exported again, all the rest is new too */
        found(r, nr, snd.rule, snd.why);
        pthread_mutex_lock(&g_mx); r->s.dead++; pthread_mutex_unlock(&g_mx);
        return 0;
    }
    e = r->g.anlz[0] ? open_(r, r->g.anlz) : ENOENT;
    if (e == -2) return 0;
    if (e && r->g.anlz[0] && (t = trouble(r, nr, e))) return t < 0 ? -1 : 0;
    if (e) found(r, nr, PR_NOT_ANALYSED, r->g.anlz[0] ? "The analysis file is missing" : "");
    else {
        size_t n = strlen(r->g.anlz);
        pre_anlz(&r->src, &m);
        close_(r);
        if (r->src.bad && r->io_errno && (t = trouble(r, nr, r->io_errno))) return t < 0 ? -1 : 0;
        if (!m.bad && n > 4 && !strcasecmp(r->g.anlz + n - 4, ".DAT")) {       /* the newer cues are in the file next to it; without one there are none */
            struct pre_marks x = m;
            memcpy(r->g.anlz + n - 4, ".EXT", 4);
            if ((e = open_(r, r->g.anlz)) == -2) return 0;
            if (!e) { pre_anlz(&r->src, &x); close_(r); x.beats = m.beats; x.lo = m.lo; x.hi = m.hi; m = x; }
        }
        if (STOP(r)) return 0;
        if (m.bad) found(r, nr, PR_ANLZ_BAD, "");
        else if (!m.beats) found(r, nr, PR_NO_GRID, "");
        uint32_t end = snd.ms > r->g.secs * 1000u ? snd.ms : r->g.secs * 1000u;        /* rekordbox gives whole seconds */
        if (end && m.last.ms > end + 2000) { where(why, sizeof why, &m.last, end); found(r, nr, PR_CUE_END, why); }
        else if (end && m.last_loop.ms > end + 2000) { where(why, sizeof why, &m.last_loop, end); found(r, nr, PR_LOOP_END, why); }
    }
    if (pre_bpm(r->g.bpm, m.lo, m.hi, why, sizeof why)) found(r, nr, PR_BPM, why);
    if (!r->g.key[0]) found(r, nr, PR_NO_KEY, "");
    if (r->p[i].twin) { snprintf(why, sizeof why, "The same as number %u here", r->p[i].twin); found(r, nr, PR_TWICE, why); }
    return 0;
}

/* ---- the same song twice ---- */
struct same { uint32_t hash, i; };
static int by_hash(const void *a, const void *b) { const struct same *x = a, *y = b; return x->hash != y->hash ? x->hash < y->hash ? -1 : 1 : (x->i > y->i) - (x->i < y->i); }
static void twins(struct run *r)
{
    struct same *k = malloc(r->s.n * sizeof *k);
    if (!k) return;
    for (uint32_t i = 0; i < r->s.n; i++) k[i] = (struct same){ r->p[i].hash, i };
    qsort(k, r->s.n, sizeof *k, by_hash);
    for (uint32_t i = 1, top = 0; i < r->s.n && !STOP(r); i++) {
        if (k[i].hash != k[top].hash) { top = i; continue; }
        for (uint32_t j = top; k[i].hash && j < i && j < top + 32; j++) {
            int d = (int)r->p[k[j].i].secs - (int)r->p[k[i].i].secs;
            if (d >= -2 && d <= 2) { r->p[k[i].i].twin = k[j].i + 1; break; }
        }
    }
    free(k);
}

static void drop(struct run *r) { free(r->p); free(r->hit); free(r); }
static void *pre_thread(void *arg)
{
    struct run *r = arg; int on, gone = 0;
    xrr_thread_tag("preflight", "xrr-preflight"); xrr_thread_background("PREFLIGHT"); xrr_thread_io_low();
    r->flac = xrr_module_switch("flac", &on) == 1 && on;
    twins(r);
    for (uint32_t i = 0; i < r->s.n && !gone && !STOP(r) && r->errors < ERRORS; i++) {
        int rc = take(r, i);
        gone = rc < 0 || (!rc && one(r, i) < 0);
        pthread_mutex_lock(&g_mx);
        if (r->s.st == PS_RUNS && !gone) { r->s.looked++; r->s.news++; }
        pthread_mutex_unlock(&g_mx);
    }
    if (!STOP(r)) {
        char why[80]; int slow = pre_speed(r->s.mb10, r->s.worst_ms);
        if (slow == PR_PAUSES) snprintf(why, sizeof why, "One read took %d ms for 64 KB", r->s.worst_ms); else snprintf(why, sizeof why, "%d.%d MB a second", r->s.mb10 / 10, r->s.mb10 % 10);
        if (slow != PR_N) found(r, 0, slow, why);
        snprintf(why, sizeof why, "%u of %u", r->s.dead, r->s.looked);
        if (pre_many(r->s.dead, r->s.looked)) found(r, 0, PR_MANY, why);
        done(r, gone ? PS_GONE : PS_DONE);
        xrr_log("PREFLIGHT USB%d %s: %s, %u of %u songs, %u do not play, %d found, %d.%d MB/s, slowest 64 KB %d ms, %ld ms and %ld ms of waiting", r->s.kind - 1, r->s.name[0] ? "a playlist" : "all",
                gone ? "taken out" : pre_word[r->s.word], r->s.looked, r->s.n, r->s.dead, r->s.hits, r->s.mb10 / 10, r->s.mb10 % 10, r->s.worst_ms, r->s.ms, r->waited);
    }
    pthread_mutex_lock(&g_mx);
    g_threads--; r->ended = 1; on = r->dropped;
    pthread_mutex_unlock(&g_mx);
    if (on) drop(r);
    return NULL;
}

/* ---- the menu's thread from here on ---- */
static void pick(const struct lib *l, uint32_t ti, struct pick *o)
{
    const struct trk *t = &l->t[ti]; uint32_t h = 2166136261u;
    const char *w[2] = { l->pool + t->title, l->pool + t->artist };
    for (int k = 0; k < 2; k++) for (const unsigned char *p = (const unsigned char *)w[k]; ; p++) { h = (h ^ (*p >= 'A' && *p <= 'Z' ? *p + 32u : *p)) * 16777619u; if (!*p) break; }
    *o = (struct pick){ t->id, !w[0][0] ? 0 : h ? h : 1, 0, t->secs };
}
static uint32_t songs(const struct lib *l, uint32_t list, struct pick **out)        /* under g_lib_mx; how many, 0 = none */
{
    uint32_t n = 0;
    if (list != PRE_STICK) {
        const struct pls *p = NULL;
        for (uint32_t i = 0; i < l->np && !p; i++) if (l->pl[i].id == list && !l->pl[i].folder) p = &l->pl[i];
        if (!p || !p->cnt || !(*out = malloc(p->cnt * sizeof **out))) return 0;
        for (; n < p->cnt; n++) pick(l, l->pl_trk[p->first + n], &(*out)[n]);
        return n;
    }
    uint8_t *seen = calloc(l->n ? l->n : 1, 1);
    *out = seen ? malloc((l->n ? l->n : 1) * sizeof **out) : NULL;
    if (*out) {                                  /* those on playlists first: they are the ones that get played */
        for (uint32_t i = 0; i < l->np; i++) for (uint32_t k = 0; !l->pl[i].folder && k < l->pl[i].cnt; k++) {
            uint32_t ti = l->pl_trk[l->pl[i].first + k];
            if (!seen[ti]) { seen[ti] = 1; pick(l, ti, &(*out)[n++]); }
        }
        for (uint32_t i = 0; i < l->n; i++) if (!seen[l->by_title[i]]) pick(l, l->by_title[i], &(*out)[n++]);
    }
    free(seen);
    return n;
}
void pre_stop(void)
{
    pthread_mutex_lock(&g_mx);
    struct run *r = g_run; int free_it = 0;
    g_run = NULL;
    if (r) { if (r->s.st == PS_RUNS) r->s.st = PS_STOPPED; __atomic_store_n(&r->stop, 1, __ATOMIC_RELEASE); r->dropped = 1; free_it = r->ended; }
    pthread_mutex_unlock(&g_mx);
    if (free_it) drop(r);
}
void pre_halt(void)
{
    pthread_mutex_lock(&g_mx);
    if (g_run && g_run->s.st == PS_RUNS) { g_run->s.st = PS_STOPPED; g_run->s.news++; __atomic_store_n(&g_run->stop, 1, __ATOMIC_RELEASE); }
    pthread_mutex_unlock(&g_mx);
}
int pre_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key) { (void)ch; (void)key; if (id == RRP_KEY_USBSTOP && op == RRP_OP_DOWN) pre_halt(); return 0; }
int pre_start(int kind, uint32_t list, const char *name)
{
    pthread_t th; pthread_attr_t at;
    pre_stop();
    pthread_mutex_lock(&g_mx); int many = g_threads >= THREADS; pthread_mutex_unlock(&g_mx);
    if (many) return -3;
    struct run *r = calloc(1, sizeof *r);
    if (!r || !(r->hit = malloc(PRE_HITS * sizeof *r->hit))) { free(r); return -2; }
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind);
    if (l) { r->s.n = songs(l, list, &r->p); r->lib_n = l->n; snprintf(r->dir, sizeof r->dir, "%s", l->dir); snprintf(r->lib, sizeof r->lib, "%s", l->file); }
    pthread_mutex_unlock(&g_lib_mx);
    if (!r->s.n) { drop(r); return -1; }
    r->s.st = PS_RUNS; r->s.kind = kind; r->fd = -1; r->began = xrr_now_ms();
    snprintf(r->s.name, sizeof r->s.name, "%s", name);
    pthread_mutex_lock(&g_mx); g_run = r; g_threads++; pthread_mutex_unlock(&g_mx);
    pthread_attr_init(&at); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED); pthread_attr_setstacksize(&at, 96 * 1024);
    int rc = pthread_create(&th, &at, pre_thread, r);
    pthread_attr_destroy(&at);
    if (!rc) return 0;
    pthread_mutex_lock(&g_mx); g_run = NULL; g_threads--; pthread_mutex_unlock(&g_mx);
    drop(r);
    return -2;
}
int pre_look(struct pre_state *o)
{
    long now = xrr_now_ms(), since; int dead = 0;
    pthread_mutex_lock(&g_mx);
    struct run *r = g_run;
    if (r) {
        *o = r->s;
        if (r->s.st == PS_RUNS) {
            since = __atomic_load_n(&r->io, __ATOMIC_ACQUIRE);
            o->ms = now - r->began - r->waited; o->silent = since && now - since > SILENT_MS; dead = since && now - since > DEAD_MS;
        }
    }
    pthread_mutex_unlock(&g_mx);
    if (!r) { memset(o, 0, sizeof *o); return 0; }
    if (dead) {                                  /* only this thread takes g_run away, so r is still there */
        xrr_log("PREFLIGHT USB%d does not answer: given up after %u songs", o->kind - 1, o->looked);
        found(r, 0, PR_NO_ANSWER, "No answer for half a minute");
        done(r, PS_DONE);
        __atomic_store_n(&r->stop, 1, __ATOMIC_RELEASE);
        pthread_mutex_lock(&g_mx); *o = r->s; pthread_mutex_unlock(&g_mx);
    }
    return 1;
}
int pre_hit(int i, struct pre_hit *o)
{
    pthread_mutex_lock(&g_mx);
    int ok = g_run && g_run->s.st != PS_RUNS && i >= 0 && i < g_run->s.hits;
    if (ok) *o = g_run->hit[g_run->order[i]];
    pthread_mutex_unlock(&g_mx);
    return ok;
}
