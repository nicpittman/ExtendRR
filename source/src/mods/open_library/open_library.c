/* open_library.c -- ExtendRR, Open Library: a waveform, title and artist for songs that rekordbox knows nothing of. See ol_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player itself plays a stick without a rekordbox library: its FOLDER list, LOAD, cues, and its own BPM. What it has no waveform for, ../wave asks
 * here. The song's file is read once more, in idle time: first its tags, then either our analysis file (ol_side.c) or all of its sound (ol_bands.c).
 * A waveform is given away when all of it is there, never half of one. Then a beat grid is looked for in it (../phrases/gridnew.c), to look at only:
 * nothing here goes into the player, and SYNC, quantise and loops know nothing of it.
 *
 * Settings: open_library = on | off (default); grid_bpm_range = 60-120 | 70-140 | 80-160 | 100-200 (default). Both followed while the player runs.
 * Asleep:   unless a stick without a rekordbox library is in (platform/media.h, rrp_media_plain): no thread, no file, no memory, nothing on the screen or in
 *           the log. Songs on a stick with a library are left alone, also those that have no three-band waveform.
 * Threads:  one of our own, begun by the first song from such a stick, ended when the last such stick is gone: the lowest class, on the second processor,
 *           reads at the lowest level. The sound thread has nothing to do with it. ../wave's thread asks and takes, the screens' threads only look and
 *           never wait. The browser's thread, which looks at the sticks anyway, says when it has looked.
 * Player:   nothing is hooked, patched or written. Read are the deck's load record and the path of its song.
 * Sticks:   the music stick is only read, and only while no deck needs it. The file is closed as soon as the deck has another song or none: USB STOP waits
 *           for an open file. ../keep says when a stick goes. What is kept goes on the ExtendRR stick, never while the player records on that stick,
 *           and never on the stick that the song is from.
 * Evidence: host tests. Not yet run on a player.
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../browse/browse.h"
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/media.h"
#include "../../platform/stockui.h"
#include "../decks/xd_need.h"
#include "../../ask/savelog.h"
#include "ol_int.h"
#include "../../ask/open_library.h"

#define GET(x)    __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define PUT(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)
#define DECK_MS 100                              /* so often the deck is asked whether it still has the song */
#ifndef OL_KEEP_MS
#define OL_KEEP_MS 20000                         /* so long the saving waits for the decks, then it is left */
#endif

enum { JOB_NONE, JOB_NEW, JOB_LOOKED, JOB_READY, JOB_TAKEN, JOB_FAILED };
static struct job {
    int state; unsigned turn;                    /* turn: another number for each song that is asked for */
    uint32_t reader; char path[512];
    uint8_t print[OL_PRINT];                     /* from LOOKED on */
    struct ol_tags tags; struct grid_new grid; uint32_t ms;                    /* grid: NONE until it is known; ms: the song's length */
    struct xrr_ol_wave wave;        /* wave: only while it is READY */
} g_job[2];                                      /* under g_mx; turn is also read without it */
static int g_runs;                               /* under g_mx: the thread is there */
static long g_goes[2];                           /* USB STOP: since then this stick is left alone, until it was seen gone */
static int g_blind = 1;                          /* nobody looks at the sticks: what was known of them may be old */
static int g_pct[2];                             /* 1 .. 99 while it is made */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t g_cv = PTHREAD_COND_INITIALIZER;

#ifndef GOES_MS
#define GOES_MS 12000                            /* the player takes a stick out by force after 10 s: one that is there then has come back */
#endif
static int on(void) { return xrr_cfg_on("open_library", 0) && xrr_mods_on(); }
static int bare_stick(int kind) { return (kind == 2 || kind == 3) && !GET(g_blind) && rrp_media_plain(kind) && !GET(g_goes[kind - 2]); }       /* we may read there */
static int awake(void) { return on() && (bare_stick(2) || bare_stick(3)); }
static int on_deck(int d, const char *path, int *kind)       /* it is loaded there, or loads, and its stick is there */
{
    uint32_t state, id; char is[512];
    if (rrp_deck_rec(d, &state, kind, &id) || (state != 18 && state != 7) || (xrr_keep_state && xrr_keep_state(d) == KEEP_ALONE)) return 0;
    return !rrp_deck_path(d, is, sizeof is) && !strcmp(is, path) && bare_stick(rrp_media_kind(is));
}

/* ------------------------------ the thread ------------------------------- */
static struct at { int deck, kind, over; unsigned turn; long looked, waited; char path[512]; uint8_t print[OL_PRINT]; } g_at;     /* what it works on */
static int still(void)                           /* the deck has that song and we may. Once no, always no: what was stopped in the middle is never taken for whole */
{
    const long now = xrr_now_ms();
    if (g_at.over || GET(g_job[g_at.deck].turn) != g_at.turn || !on() || !bare_stick(rrp_media_kind(g_at.path))) { g_at.over = 1; return 0; }
    if (g_at.looked && now - g_at.looked < DECK_MS) return 1;
    g_at.looked = now;
    g_at.over = !on_deck(g_at.deck, g_at.path, &g_at.kind);
    return !g_at.over;
}
static int busy(int kind)                        /* somebody else needs a stick: a deck that loads or has little ready, LISTEN, a recording on this one */
{
    static struct xd_info x;
    if (xrr_browse_loads() || xd_decks_need() || ls_held || (kind == 3 && rrp_stock_records() > 0)) return 1;
    for (int i = 0; i < xd_count(); i++) if (!xd_get(i, &x) && xd_loads(&x)) return 1;
    return 0;
}
static int may(void)                             /* before each read of the song's file */
{
    while (still()) {
        if (!busy(g_at.kind)) return 1;
        usleep(20000); g_at.waited += 20;
    }
    return 0;
}
static int own_stick(char *stick, size_t n)      /* the ExtendRR stick's folder, open. Not if the song is from there: a music stick is never written, and no file is held on it */
{
    char s[330]; const int root = savelog_stick(stick, n);
    snprintf(s, sizeof s, "%s/", stick);
    const int kind = root < 0 ? 0 : rrp_media_kind(s);
    if (root < 0 || (kind != rrp_media_kind(g_at.path) && !(kind > 1 && kind < 4 && GET(g_goes[kind - 2])))) return root;
    close(root);
    return -1;
}
static int take_up(int state)                    /* the next deck with a job in that state: 1 = g_at is about it */
{
    int found = 0;
    pthread_mutex_lock(&g_mx);
    for (int d = 0; d < 2 && !found; d++) if (g_job[d].state == state) {
        found = 1; g_at.deck = d; g_at.turn = g_job[d].turn; g_at.looked = g_at.waited = 0; g_at.over = 0;
        memcpy(g_at.path, g_job[d].path, sizeof g_at.path); memcpy(g_at.print, g_job[d].print, OL_PRINT);
    }
    pthread_mutex_unlock(&g_mx);
    return found;
}
static void say(int state, struct xrr_ol_wave *w, const struct ol_tags *t)       /* the job is so far, unless there is another one by now; then the waveform is nobody's */
{
    struct job *j = &g_job[g_at.deck];
    pthread_mutex_lock(&g_mx);
    if (j->turn == g_at.turn) {
        if (t) j->tags = *t;
        memcpy(j->print, g_at.print, OL_PRINT);
        if (w) { j->wave = *w; w->bands = NULL; }
        PUT(j->state, state);
    }
    pthread_mutex_unlock(&g_mx);
    if (w) free(w->bands);
}
static void keep(const struct ol_song *o);
static void grid(struct ol_song *o)              /* ours, from its waveform: about a second on the player's processor (estimated). No file is open */
{
    static const char *const SAID[] = { "no beat grid", "perhaps a beat grid", "a beat grid" }; const long t0 = xrr_now_ms(); const int made = !o->has_grid;
    if (made && !(o->has_grid = !grid_new(o->bands, o->count, &o->grid))) return;
    pthread_mutex_lock(&g_mx);
    struct job *j = &g_job[g_at.deck];
    if (j->turn == g_at.turn) { j->grid = o->grid; j->ms = o->ms; }
    pthread_mutex_unlock(&g_mx);
    if (made) xrr_log("OPENLIB deck %d: %s, %ld ms", g_at.deck + 1, SAID[o->grid.sure], xrr_now_ms() - t0);
}
static int hand_over(const struct ol_song *o)    /* a copy of the waveform for ../wave: 0, or -1 = no memory */
{
    struct xrr_ol_wave w = { malloc((size_t)o->count * 3), o->count };
    if (!w.bands) return -1;
    memcpy(w.bands, o->bands, (size_t)o->count * 3); say(JOB_READY, &w, NULL);
    return 0;
}
static void look(void)                           /* a new job: its tags, and our analysis file if there is one. Tens of ms */
{
    struct ls_file f; struct ol_tags t; struct ol_song o = { 0 }; char stick[320]; const long t0 = xrr_now_ms();
    if (ls_file_open(&f, g_at.path, may)) { if (still()) xrr_log("OPENLIB deck %d: its file cannot be opened", g_at.deck + 1); say(still() ? JOB_FAILED : JOB_NONE, NULL, NULL); return; }
    ol_tags_read(&f, &t);
    if (!f.stop) say(JOB_NEW, NULL, &t);         /* the name is there before anything else */
    const int bad = f.stop ? 1 : ol_print(&f, g_at.print);
    ls_file_close(&f);
    if (bad || !may()) { say(still() ? JOB_FAILED : JOB_NONE, NULL, NULL); return; }
    const int root = own_stick(stick, sizeof stick);
    const int have = root >= 0 && !ol_side_read(root, g_at.print, &o) && !hand_over(&o);
    if (root >= 0) close(root);
    if (have) xrr_log("OPENLIB deck %d: title %s, artist %s, its waveform was on the ExtendRR stick, %ld ms", g_at.deck + 1, t.title[0] ? "yes" : "no", t.artist[0] ? "yes" : "no", xrr_now_ms() - t0);
    else say(JOB_LOOKED, NULL, NULL);
    if (have) { const int old = !o.has_grid; grid(&o); if (old && o.has_grid) keep(&o); }       /* kept before there were grids, or by an older method */
    free(o.bands);
}
static const char *const WHY[] = { "", "its file cannot be read", "this kind of file cannot be read here", "no memory", "its stick is gone", "stopped", "damaged", "longer than an hour" };
enum { BROKEN = LS_NOT_NOW + 1, TOO_LONG };
static void other(void)                          /* the other deck has a new song: its name does not wait until this one is done */
{
    if (GET(g_job[!g_at.deck].state) != JOB_NEW) return;
    const struct at was = g_at;
    if (take_up(JOB_NEW)) look();
    g_at = was;
}
static int make(struct ol_bands *b, uint32_t *ms)            /* all of the sound, once: 0 or LS_NO_... */
{
    struct room { struct ls_dec d; int16_t pcm[2 * LS_MOST]; } *r = malloc(sizeof *r); uint64_t frames = 0; int k = 1, bad = 0;
    int why = r ? ls_dec_open(&r->d, g_at.path, 0, may) : LS_NO_MEMORY;
    if (why) { free(r); return why; }
    struct ls_dec *d = &r->d;
    if (ol_bands_open(b, d->rate) || ls_dec_seek(d, 0)) why = LS_NO_FORMAT;
    while (!why && still() && (k = ls_dec_read(d, r->pcm)) > 0) {
        frames += (uint32_t)k;
        if ((bad = ol_bands_add(b, r->pcm, k))) why = bad > 0 ? TOO_LONG : LS_NO_MEMORY;
        const uint32_t read = (uint32_t)((uint64_t)(d->f.at + d->f.n) * 100 / d->f.size);
        other();
        PUT(g_pct[g_at.deck], read < 1 ? 1 : read > 99 ? 99 : (int)read);
    }
    if (!why && !still()) why = LS_NOT_NOW;
    if (!why && (k || d->f.stop)) why = d->f.stop == 2 ? LS_NO_STICK : BROKEN;       /* only 0 is the end of the song */
    *ms = (uint32_t)(frames * 1000 / d->rate);
    ls_dec_close(d);                            /* first the file: USB STOP waits for it */
    ol_bands_end(b);
    if (!why && !b->n) why = BROKEN;
    free(r);
    return why;
}
static int news(void) { return GET(g_job[0].state) == JOB_NEW || GET(g_job[1].state) == JOB_NEW; }
static void keep(const struct ol_song *o)       /* on the ExtendRR stick, for the next time */
{
    static const char *const SAID[] = { "kept", "not kept: the ExtendRR stick is full", "not kept: the ExtendRR stick is write-protected",
                                        "not kept: there is no room for more of them", "not kept: writing failed" };
    char stick[320], usb2[160]; int root = -1;
    snprintf(usb2, sizeof usb2, "%s/usb2/", rrp_media_root());
    for (long t0 = xrr_now_ms(); awake() && !news() && xrr_now_ms() - t0 < OL_KEEP_MS; usleep(50000)) {
        if (busy(0)) continue;
        if ((root = own_stick(stick, sizeof stick)) < 0) return;
        if (strncmp(stick, usb2, strlen(usb2)) || rrp_stock_records() <= 0) break;
        close(root); root = -1;                  /* it records there: perhaps not for long */
    }
    if (root < 0) return;
    const int rc = ol_side_save(root, g_at.print, o);
    close(root);
    xrr_log("OPENLIB %s", SAID[rc]);
}
static void work(void)                           /* a job that is looked at, and there was no file of ours */
{
    struct ol_bands b; struct ol_song o = { 0 }; uint32_t ms = 0; const long t0 = xrr_now_ms();
    memset(&b, 0, sizeof b);
    PUT(g_pct[g_at.deck], 1);
    int why = make(&b, &ms);
    if (why && !still()) why = LS_NOT_NOW;
    if (!why) {
        o.bands = b.b; o.count = b.n; o.ms = ms;
        if (hand_over(&o)) why = LS_NO_MEMORY;
    }
    if (why) say(why == LS_NOT_NOW ? JOB_NONE : JOB_FAILED, NULL, NULL);
    PUT(g_pct[g_at.deck], 0);
    if (why) xrr_log("OPENLIB deck %d: no waveform: %s, after %ld ms", g_at.deck + 1, WHY[why], xrr_now_ms() - t0);
    else xrr_log("OPENLIB deck %d: a waveform of %u s in %ld ms, %ld ms of it for the decks", g_at.deck + 1, (unsigned)(ms / 1000), xrr_now_ms() - t0, g_at.waited);
    if (!why) { grid(&o); keep(&o); }
    ol_bands_free(&b);
}
static void *worker(void *arg)
{
    (void)arg;
    xrr_thread_tag("openlib", "xrr-openlib");
    xrr_thread_io_low();
    xrr_thread_background("OPENLIB");
    for (;;) {
        if (awake() && take_up(JOB_NEW)) { look(); continue; }       /* names first: it is quick */
        if (awake() && take_up(JOB_LOOKED)) { work(); continue; }
        pthread_mutex_lock(&g_mx);
        while (awake() && g_job[0].state != JOB_NEW && g_job[1].state != JOB_NEW && g_job[0].state != JOB_LOOKED && g_job[1].state != JOB_LOOKED) pthread_cond_wait(&g_cv, &g_mx);
        const int ends = !awake();
        for (int d = 0; ends && d < 2; d++) {                        /* the names stay: a deck may play on from memory */
            free(g_job[d].wave.bands); g_job[d].wave.bands = NULL; g_job[d].reader = 0; PUT(g_job[d].state, JOB_NONE);
        }
        if (ends) g_runs = 0;
        pthread_mutex_unlock(&g_mx);
        if (ends) return NULL;
    }
    return NULL;
}

/* ------------------------------ for the others --------------------------- */
int xrr_openlib_wave(int deck, uint32_t reader, const char *path, struct xrr_ol_wave *o)
{
    int rc = OL_NONE, kind;
    if (deck < 0 || deck > 1 || !on() || !bare_stick(rrp_media_kind(path)) || strlen(path) >= sizeof g_job[0].path) return OL_NONE;
    struct job *j = &g_job[deck];
    if (pthread_mutex_trylock(&g_mx)) return OL_ON_ITS_WAY;      /* never behind a thread of the lowest class: ../wave asks again */
    const int known = j->turn && j->reader == reader && !strcmp(j->path, path);
    if (known && j->state == JOB_READY) { *o = j->wave; j->wave.bands = NULL; PUT(j->state, JOB_TAKEN); rc = OL_THERE; }
    else if (known && (j->state == JOB_NEW || j->state == JOB_LOOKED)) rc = OL_ON_ITS_WAY;
    else if (!(known && j->state == JOB_FAILED) && on_deck(deck, path, &kind)) {
        if (!g_runs) { pthread_t t; g_runs = !pthread_create(&t, NULL, worker, NULL); if (g_runs) pthread_detach(t); }
        if (g_runs) {
            free(j->wave.bands); j->wave.bands = NULL;
            if (!known) { memset(&j->tags, 0, sizeof j->tags); memset(&j->grid, 0, sizeof j->grid); }
            j->reader = reader; snprintf(j->path, sizeof j->path, "%s", path);
            PUT(j->turn, j->turn + 1 ? j->turn + 1 : 1); PUT(j->state, JOB_NEW); rc = OL_ON_ITS_WAY;
            pthread_cond_signal(&g_cv);
        }
    }
    pthread_mutex_unlock(&g_mx);
    return rc;
}
static const struct job *asked(int deck, int *busy)          /* what we know of the song on that deck, and g_mx is ours; NULL = nothing, or, with busy, not now */
{
    char is[512]; *busy = 0;
    if (deck < 0 || deck > 1 || !GET(g_job[deck].turn) || !on() || rrp_deck_path(deck, is, sizeof is)) return NULL;
    if (!bare_stick(rrp_media_kind(is)) && !(xrr_keep_state && xrr_keep_state(deck) == KEEP_ALONE)) return NULL;       /* what is there now may be another stick with a song of that name */
    if (pthread_mutex_trylock(&g_mx)) { *busy = 1; return NULL; }        /* a screen's thread does not wait for one of the lowest class: the next look finds it */
    if (!strcmp(g_job[deck].path, is)) return &g_job[deck];
    pthread_mutex_unlock(&g_mx);
    return NULL;
}
int xrr_openlib_song(int deck, char *title, char *artist, size_t cap)
{
    int busy; const struct job *j = asked(deck, &busy);
    if (!j) return 0;
    const int known = j->tags.title[0] != 0;
    if (known) { snprintf(title, cap, "%s", j->tags.title); snprintf(artist, cap, "%s", j->tags.artist); }
    pthread_mutex_unlock(&g_mx);
    return known;
}
static int range_low(void)                       /* "60-120": its first number */
{
    char v[24]; const int low = xrr_cfg("grid_bpm_range", v, sizeof v) > 0 ? atoi(v) : GN_LOW;
    return low == 60 || low == 70 || low == 80 ? low : GN_LOW;
}
int xrr_openlib_grid(int deck, struct xrr_ol_grid *o)
{
    int busy; const struct job *j = asked(deck, &busy); struct grid_fold f;
    if (!j) return -busy;
    const struct grid_new g = j->grid; const uint32_t end = j->ms;
    pthread_mutex_unlock(&g_mx);
    if (g.sure == GN_NONE) return 0;
    grid_fold(&g, range_low(), &f); memset(o, 0, sizeof *o);
    o->first = f.first; o->beat = f.beat; o->one = f.one; o->sure = g.sure == GN_SURE; o->end = end;
    return 1;
}
int xrr_openlib_makes(int deck) { return deck < 0 || deck > 1 || !on() ? 0 : GET(g_pct[deck]); }

void xrr_openlib_goes(int kind) { if (kind == 2 || kind == 3) PUT(g_goes[kind - 2], xrr_now_ms() | 1); }
void xrr_openlib_sticks(int looks)
{
    for (int i = 0; i < 2; i++) {
        const long at = GET(g_goes[i]);
        if (at && looks && (rrp_media_state(i + 2) == RRP_STICK_NONE || xrr_now_ms() - at > GOES_MS)) PUT(g_goes[i], 0);
    }
    PUT(g_blind, !looks);
    if (awake() || pthread_mutex_trylock(&g_mx)) return;         /* the next look comes soon */
    if (g_runs) pthread_cond_signal(&g_cv);                      /* it ends itself */
    pthread_mutex_unlock(&g_mx);
}

static int open_library_init(void) { return 0; }
static void open_library_live(int want) { (void)want; }          /* it has to be there, or the menu cannot switch it: the thread and all who ask look at on() themselves */

const xrr_module xrr_mod_open_library = { .name = "open_library", .def_on = 0, .init = open_library_init, .dynamic = 1, .live = open_library_live };
