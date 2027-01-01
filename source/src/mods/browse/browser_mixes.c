/* browser_mixes.c -- ExtendRR: the MODS browser's list BEST MATCHES: songs of the stick that go
 * with what plays, best first.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What goes with it, and how well, is best.c (key and tempo: mixes.c). Here: what the decks play and which
 * of them counts, and when the list has to be made again. The menu thread only asks and takes the answer;
 * the browse worker, in idle time, copies what it needs of the library (radio/radio_lib.c, a few hundred
 * songs per hold of g_lib_mx), works on the copy and drops it soon after the list was left. No file is read.
 *
 * Which deck (mixes.h mix_deck): the one that plays; when both play, the one loaded last, because the
 * next track follows that one. While the list is on screen it stays with its deck as long as that deck
 * plays, so listening to the other deck does not change it. PUSH, MATCHES FOR changes over by hand; that
 * holds until the browser is opened again or the track goes.
 *
 * Its key comes from the stick's library, its BPM now from the player (without that: from the library).
 * The next track goes to the other deck: its tempo range is the largest change accepted (WIDE counts
 * as 16 %, unknown as 6 %), and its Master Tempo says whether a tempo change moves the key.
 *
 * Or for a song of the list (LIST MENU, More like it, Songs that fit): then the decks change nothing.
 *
 * Tracks on the decks are left out, as they were when the list was made for this track: one that was
 * loaded from the list since stays where it is, with its deck mark.
 */
#include <stdlib.h>
#include "browse_int.h"
#include "browser_in.h"
#include "../tempo/tempo.h"
#include "best.h"
#include "chips.h"
#include "brw_look.h"
#include "../radio/radio_songs.h"
#include "../setlist/history.h"

#define KEEP      200                            /* the best ones: more is not a choice any more */
#define LEFT_MS   5000                           /* not on screen for so long: the copy of the library goes */
#define LOOK_MS   250                            /* how often the decks are read */
#define STILL_MS  1000                           /* a change counts when it has stayed this long */
#define REACH_WIDE 16
#define REACH_UNKNOWN 6

struct ask {                                     /* what the list is for */
    int song;                                    /* 1 = for a song of the list (LIST MENU, Songs that fit): not for a deck, and the decks change nothing */
    int deck, held;                              /* -1: neither deck has a track; held: chosen with PUSH */
    int kind; uint32_t id, file;                 /* its track; without an id (from a folder): its path, hashed */
    int listed;                                  /* the library knows it */
    int plays, other, mtoff;                     /* brw_mix */
    char key[16];                                /* as the library writes it */
    mix_ask m;
};
struct out { int kind; uint32_t id; char rel[256]; };        /* on a deck: left out */
static struct ask g_ask = { .deck = -1 };        /* what the list should be for */
static struct out g_out[DECKS_MOST];
static int g_src;                                /* .. on this stick */

struct answer { unsigned nr; int n; char genre[PICK_NAME]; mix_fit fit[KEEP]; uint32_t id[KEEP]; };
static pthread_mutex_t g_ask_mx = PTHREAD_MUTEX_INITIALIZER;     /* the next two, between the menu and the worker */
static struct { unsigned nr; int src; long seen; struct ask a; struct out out[DECKS_MOST]; } g_quest;    /* the question; nr 0: none yet. seen: when the list was last on screen */
static struct answer g_answer; static unsigned g_answers;         /* .nr: of the question it answers; how many so far */

static struct ask g_shown = { .deck = -1 };      /* the menu's: what the list on screen is for .. */
static struct answer g_got;                    /* .. and its songs */
static unsigned g_taken; static int g_wait;      /* answers taken; nothing to show before the next one comes */
static brw_mix g_head = { .deck = -1, .fit = g_got.fit, .genre = g_got.genre };
static volatile int g_newer = -1;                /* of decks 1 and 2 the one loaded last */
static volatile unsigned g_when[DECKS_MOST];     /* every deck: the higher, the later it was loaded; 0 = not since power on */

/* ------------------------------- the decks -------------------------------- */
struct deck { int has, loads, plays, kind; uint32_t id; struct rrp_tempo t; char path[512]; };

static int rec_track(int d, uint32_t *st, int *kind, uint32_t *id)       /* the deck's load record names a track */
{
    return !rrp_deck_rec(d, st, kind, id) && *id && !rrp_deck_bare(*st);
}
int brw_mix_newest(unsigned of)
{
    int best = -1;
    for (int d = 0; d < DECKS_MOST; d++) if (of >> d & 1 && (best < 0 || g_when[d] > g_when[best])) best = d;
    return best;
}
void brw_mix_watch(void)
{
    static struct { uint32_t st, id; int kind; } was[DECKS_MOST]; static int known; static unsigned loads;
    for (int d = 0; d < DECKS_MOST; d++) {
        struct xdeck x; uint32_t st = 0, id = 0; int kind = 0, has = d < 2 ? rec_track(d, &st, &kind, &id) : d < decks_now() && xdeck_now(d, &x) && x.id;
        if (d > 1 && has) { st = x.loads ? 7 : 18; kind = x.kind; id = x.id; }
        if (known && has && (id != was[d].id || kind != was[d].kind || (st == RRP_DECK_LOADING && was[d].st != RRP_DECK_LOADING))) { g_when[d] = ++loads; if (d < 2) g_newer = d; }
        was[d].st = st; was[d].id = has ? id : 0; was[d].kind = kind;
    }
    known = 1;
}
static void decks_read(struct deck k[DECKS_MOST])
{
    static struct deck was[2];                   /* a record caught in the middle of an update: as before */
    for (int d = 0; d < 2; d++) {
        struct deck n = { .t = { 0, 0, 0, 1 } };
        struct rrp_transport tr; uint32_t st = 0, seen; int rc;
        n.has = rec_track(d, &st, &n.kind, &n.id);
        n.loads = st == RRP_DECK_LOADING;
        if (!n.has) n.kind = 0, n.id = 0;
        rc = rrp_deck_transport(d, &tr, &seen);
        if (rc == 0) n.has = 1, n.plays = tr.playing;
        else if (rc == RRP_TR_MOVING) n.plays = n.has && was[d].plays;
        rc = rrp_deck_tempo(d, &n.t);
        if (rc == RRP_TR_MOVING) n.t = was[d].t;
        if (!n.has || rrp_deck_path(d, n.path, sizeof n.path)) n.path[0] = 0;
        k[d] = was[d] = n;
    }
    for (int d = 2; d < DECKS_MOST; d++) {       /* the extra decks: their Master Tempo is taken as on, their range as not known */
        struct xdeck x; k[d] = (struct deck){ .t = { 0, 0, 0, 1 } };
        if (d >= decks_now() || !xdeck_now(d, &x) || !x.id) continue;
        k[d].has = 1; k[d].loads = x.loads; k[d].plays = x.playing; k[d].kind = x.kind; k[d].id = x.id; k[d].t.bpm = x.bpm_x100;
    }
}

/* where in the stick's folder the deck's file is ("/Contents/..."), "" = not known; under g_lib_mx */
static const char *file_rel(const char *path)
{
    for (int i = 0; i < MAX_LIBS; i++) {
        size_t n = g_lib[i] ? strlen(g_lib[i]->dir) : 0;
        if (n && !strncmp(path, g_lib[i]->dir, n) && path[n] == '/') return path + n;
    }
    return "";
}

/* the next deck after d that has a song, -1 = no other one has */
static int next_deck(const struct deck k[DECKS_MOST], int d)
{
    for (int i = 1; i < DECKS_MOST; i++) if (k[(d + i) % DECKS_MOST].has) return (d + i) % DECKS_MOST;
    return -1;
}
/* by itself it is for deck 1 or 2; for an extra deck when the DJ chose it */
static void ask_take(struct ask *q, const struct deck k[DECKS_MOST], int now, int held)
{
    const int has[2] = { k[0].has, k[1].has }, plays[2] = { k[0].plays, k[1].plays };
    memset(q, 0, sizeof *q);
    q->m.key = -1;
    q->deck = now > 1 && held && k[now].has ? now : mix_deck(has, plays, g_newer, now > 1 ? -1 : now, held);
    if (q->deck < 0) return;
    const struct deck *a = &k[q->deck], *b = &k[q->deck < 2 ? !q->deck : plays[0] && !plays[1]];      /* b: where the next song goes; for an extra deck a deck of the two that stands */
    q->held = held && q->deck == now;
    q->kind = a->kind; q->id = a->id; q->plays = a->plays; q->other = next_deck(k, q->deck) + 1;
    if (!q->id) for (const char *p = a->path; *p; p++) q->file = (uint32_t)((q->file ^ (uint8_t)*p) * 16777619u);
    uint32_t own = a->t.own;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(a->kind);
    int ti = l ? brw_lib_find(l, a->id) : -1;
    /* this id, but another file: not from the library. While it loads, the path is still the last track's */
    if (ti >= 0 && a->path[0] && !a->loads && strcmp(file_rel(a->path), l->pool + l->t[ti].path)) ti = -1;
    if (ti >= 0) {
        q->listed = 1;
        snprintf(q->key, sizeof q->key, "%s", l->pool + l->t[ti].key);
        q->m.key = (int)l->t[ti].keyn - 1;
        if (!own) own = l->t[ti].bpm_x100;
    }
    pthread_mutex_unlock(&g_lib_mx);
    q->m.bpm = a->t.bpm ? a->t.bpm : own;
    int r = xrr_tempo_range(b->t.range);
    q->m.reach = 100 * (!r ? REACH_UNKNOWN : r > REACH_WIDE ? REACH_WIDE : r);
    q->m.follows = !b->t.master_tempo;
    q->m.shift = a->t.master_tempo ? 0 : mix_cents(q->m.bpm, own);
    q->mtoff = !a->t.master_tempo || !b->t.master_tempo;
}
/* for song id of a stick: as the library has it. It is on no deck yet: the tempo range is not known, Master Tempo taken as on */
static void ask_song(struct ask *q, int kind, uint32_t id)
{
    memset(q, 0, sizeof *q);
    q->song = q->plays = 1; q->kind = kind; q->id = id; q->m.key = -1; q->m.reach = 100 * REACH_UNKNOWN;
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind);
    const int ti = l ? brw_lib_find(l, id) : -1;
    if (ti >= 0) { q->listed = 1; snprintf(q->key, sizeof q->key, "%s", l->pool + l->t[ti].key); q->m.key = (int)l->t[ti].keyn - 1; q->m.bpm = l->t[ti].bpm_x100; }
    pthread_mutex_unlock(&g_lib_mx);
}
static int near(long a, long b, long d) { return a - b <= d && b - a <= d; }
static int same_track(const struct ask *a, const struct ask *b) { return a->song == b->song && a->deck == b->deck && a->kind == b->kind && a->id == b->id && a->file == b->file && a->listed == b->listed; }
static int same(const struct ask *a, const struct ask *b)        /* 0.05 BPM is less than a tenth of a percent */
{
    return same_track(a, b) && a->plays == b->plays && a->other == b->other && a->mtoff == b->mtoff && a->m.key == b->m.key && !a->m.bpm == !b->m.bpm &&
           near((long)a->m.bpm, (long)b->m.bpm, 5) && a->m.reach == b->m.reach && a->m.follows == b->m.follows && near(a->m.shift, b->m.shift, 1);
}
static void take(const struct ask *q, const struct deck k[DECKS_MOST])    /* the list is for this from now on */
{
    int other = !same_track(q, &g_ask);
    g_ask = *q;
    if (k) for (int d = 0; d < DECKS_MOST; d++) {         /* what is on the decks now is left out */
        g_out[d].kind = k[d].kind; g_out[d].id = k[d].id;
        pthread_mutex_lock(&g_lib_mx);
        snprintf(g_out[d].rel, sizeof g_out[d].rel, "%s", k[d].loads ? "" : file_rel(k[d].path));
        pthread_mutex_unlock(&g_lib_mx);
    }
    if (q->song) xrr_log("BRW_MIX for song %u of the list: key '%s' (%d), BPM %u.%02u", (unsigned)q->id, q->key, q->m.key, (unsigned)q->m.bpm / 100, (unsigned)q->m.bpm % 100);
    else if (other || k) xrr_log("BRW_MIX for deck %d%s: key '%s' (%d), BPM %u.%02u, change up to %d %%%s", q->deck + 1, q->held ? " (PUSH)" : q->plays ? "" : " (not playing)",
                            q->key, q->m.key, (unsigned)q->m.bpm / 100, (unsigned)q->m.bpm % 100, q->m.reach / 100, q->mtoff ? ", Master Tempo off" : "");
}

/* ---------------------------- question and answer -------------------------- */
static void post(void)
{
    pthread_mutex_lock(&g_ask_mx);
    g_quest.nr++; g_quest.src = g_src; g_quest.seen = xrr_now_ms(); g_quest.a = g_ask; memcpy(g_quest.out, g_out, sizeof g_out);
    pthread_mutex_unlock(&g_ask_mx);
}
static void blank(void)                          /* the list on screen is for another track: nothing until the answer */
{
    g_shown = g_ask; g_got.n = 0; g_got.genre[0] = 0;
    g_wait = g_ask.deck >= 0 && (g_ask.m.key >= 0 || g_ask.m.bpm);
}
static int answered(void)                        /* takes the answer to the last question: 1 = there is a new one, 2 = for another track than before */
{
    int r = 0;
    pthread_mutex_lock(&g_ask_mx);
    g_quest.seen = xrr_now_ms();
    if (g_answers != g_taken && g_answer.nr == g_quest.nr) { g_got = g_answer; g_taken = g_answers; g_wait = 0; r = same_track(&g_shown, &g_ask) ? 1 : 2; g_shown = g_ask; }
    pthread_mutex_unlock(&g_ask_mx);
    return r;
}

/* ------------------------------ for browser.c ------------------------------ */
int brw_mix_open(int src, uint32_t song)
{
    struct deck k[DECKS_MOST]; struct ask q; const int was = g_src;
    decks_read(k); if (song) ask_song(&q, src, song); else ask_take(&q, k, -1, 0);
    take(&q, k); g_src = src; post();
    if (src == was && same_track(&q, &g_shown) && !g_wait) return 0;         /* the old list until the new one is there */
    blank();
    return 1;
}
int brw_mix_other(void)
{
    struct deck k[DECKS_MOST]; struct ask q;
    decks_read(k);
    const int to = g_ask.song || g_ask.deck < 0 ? -1 : next_deck(k, g_ask.deck);
    if (to < 0) return -1;
    ask_take(&q, k, to, 1);
    take(&q, k); post(); blank();
    return q.deck;
}
int brw_mix_tick(long now)
{
    static struct ask seen; static long since, last;
    struct deck k[DECKS_MOST]; struct ask q;
    if (!g_ask.song && now - last >= LOOK_MS) {
        last = now;
        decks_read(k);
        int d = g_ask.deck, there = d >= 0 && k[d].has && k[d].kind == g_ask.kind && k[d].id == g_ask.id;
        ask_take(&q, k, there ? d : -1, g_ask.held);
        if (same(&q, &g_ask)) since = 0;
        else if (!since || !same(&q, &seen)) { seen = q; since = now; }
        else if (now - since >= STILL_MS) { since = 0; take(&q, same_track(&q, &g_ask) ? NULL : k); post(); }
    }
    return answered();
}
void brw_mix_ref(struct brw_ref *r)
{
    struct deck k[DECKS_MOST]; struct ask q;
    memset(r, 0, sizeof *r); r->key = -1;
    const int open = brw_v.lvl == L_TRK && brw_v.cat == C_MIX && g_ask.held;       /* the deck that the DJ chose there; everywhere else the one that plays */
    decks_read(k); ask_take(&q, k, open ? g_ask.deck : -1, open);
    if ((r->deck = q.deck) < 0) return;
    r->kind = q.kind; r->id = q.id; r->bpm = q.m.bpm; r->m = q.m;
    if (q.deck < 2 && !xrr_keys_deck(q.deck, r->keyt, sizeof r->keyt)) r->key = xrr_keys_index(r->keyt);          /* as the green keys in the list */
    if (r->key < 0 && (r->key = q.m.key) >= 0) xrr_keys_text(q.key, r->keyt, sizeof r->keyt);
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = q.listed ? brw_lib_of(q.kind) : NULL; const int ti = l ? brw_lib_find(l, q.id) : -1;
    if (ti >= 0) snprintf(r->genre, sizeof r->genre, "%s", l->pool + l->t[ti].genre);
    pthread_mutex_unlock(&g_lib_mx);
}
const uint32_t *brw_mix_songs(const struct lib *l, uint32_t *n)
{
    static uint32_t ti[KEEP]; int m = 0;
    for (int i = 0; i < g_got.n; i++) {
        const int t = brw_lib_find(l, g_got.id[i]);
        if (t < 0) continue;                     /* gone from the stick since */
        ti[m] = (uint32_t)t; g_got.id[m] = g_got.id[i]; g_got.fit[m++] = g_got.fit[i];
    }
    *n = (uint32_t)(g_got.n = m);
    return ti;
}

/* ----------------------------- the browse worker --------------------------- */
/* on a deck: by id on its own stick, by file on a copy of that stick */
static int on_deck(const struct out out[DECKS_MOST], const struct lib *l, const struct trk *t)
{
    for (int d = 0; d < DECKS_MOST; d++)
        if ((out[d].id == t->id && out[d].kind == l->kind) || (out[d].rel[0] && !strcmp(out[d].rel, l->pool + t->path))) return 1;
    return 0;
}
static void played(pick_lib *l, int kind)        /* since power on, from either stick: pick_song.used */
{
    struct xrr_played *h = malloc(HIST_MAX * sizeof *h);
    for (uint32_t s = 0; s < l->n; s++) l->song[s].used = 0;
    for (int i = h ? xrr_history(h, HIST_MAX) : 0; i-- > 0; ) {
        const int at = h[i].kind == kind ? pick_find(l, h[i].id) : -1;
        const uint32_t what = at < 0 ? pick_what(h[i].title, h[i].artist) : l->song[at].what;
        for (uint32_t s = 0; what && s < l->n; s++) if (l->song[s].what == what) l->song[s].used = 1;
    }
    free(h);
}
void brw_mix_work(long now)
{
    static pick_lib songs; static int kind; static unsigned gen, done;       /* the copy, of which stick and library; the question answered last */
    static struct answer a; struct ask q; struct out out[DECKS_MOST]; int src, on;
    pthread_mutex_lock(&g_ask_mx);
    a.nr = g_quest.nr; src = g_quest.src; q = g_quest.a; memcpy(out, g_quest.out, sizeof out); on = g_quest.nr && now - g_quest.seen < LEFT_MS;
    pthread_mutex_unlock(&g_ask_mx);
    if (!on) { if (kind) { pick_free(&songs); kind = 0; } return; }
    const unsigned is = __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE);
    if (kind == src && gen == is && done == a.nr) return;
    const long t0 = xrr_now_ms();
    if (kind != src || gen != is) { pick_free(&songs); kind = src; radio_lib_read(&songs, src, &gen); }      /* without memory: no songs, and not again before something changes */

    best_song about = { 0 };
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = q.listed ? brw_lib_of(q.kind) : NULL;
    const int ti = l ? brw_lib_find(l, q.id) : -1;
    if (ti >= 0) {
        about.id = q.kind == src ? q.id : 0;
        about.what = pick_what(l->pool + l->t[ti].title, l->pool + l->t[ti].artist);
        pick_genre(l->pool + l->t[ti].genre, about.genre);
    }
    pthread_mutex_unlock(&g_lib_mx);
    played(&songs, src);
    const int n = q.deck < 0 ? 0 : best_rank(&songs, &about, &q.m, a.fit, KEEP);

    pthread_mutex_lock(&g_lib_mx);
    l = brw_lib_of(src); a.n = 0;
    for (int i = 0; l && i < n; i++) {
        const uint32_t id = songs.song[a.fit[i].at].id; const int t = brw_lib_find(l, id);
        if (t < 0 || on_deck(out, l, &l->t[t])) continue;
        a.id[a.n] = id; a.fit[a.n++] = a.fit[i];
    }
    pthread_mutex_unlock(&g_lib_mx);
    brw_font_text(a.genre, sizeof a.genre, about.genre, strlen(about.genre));
    done = a.nr;
    pthread_mutex_lock(&g_ask_mx);
    g_answer = a; g_answers++;
    pthread_mutex_unlock(&g_ask_mx);
    xrr_log("BRW_MIX %d of %u songs listed, genre '%s', the first for: %s, %ld ms", a.n, (unsigned)songs.n, a.genre, a.n ? brw_mix_why(a.fit) : "-", xrr_now_ms() - t0);
}

/* ------------------------------- words ------------------------------------ */
void brw_mix_tempo(const mix_fit *f, char *o, size_t n)
{
    int t = ((f->tempo < 0 ? -f->tempo : f->tempo) + 5) / 10;             /* in 0.1 % */
    if (f->nobpm) snprintf(o, n, "?");
    else snprintf(o, n, "%s%d.%d", !t ? "" : f->tempo < 0 ? "-" : "+", t / 10, t % 10);
}
void brw_mix_bpm(uint32_t v, char *o, size_t n)
{
    if (v) snprintf(o, n, "%u.%u", (unsigned)(v + 5) / 100, (unsigned)(v + 5) % 100 / 10);      /* rounded like the player's */
    else snprintf(o, n, "?");
}
void brw_mix_empty(const brw_mix *m, char big[32], char small[64])
{
    char bpm[12];
    brw_mix_bpm(m->bpm, bpm, sizeof bpm);
    if (m->wait) { snprintf(big, 32, "LOOKING FOR MATCHES"); small[0] = 0; }
    else if (m->deck < 0) { snprintf(big, 32, "NO SONG ON A DECK"); snprintf(small, 64, "Load a song: this list shows the songs that fit"); }
    else if (!m->bpm && !m->keyt[0]) { snprintf(big, 32, "KEY AND BPM UNKNOWN"); if (m->song) snprintf(small, 64, "Analyse the song in rekordbox"); else snprintf(small, 64, "Analyse the song on deck %d in rekordbox", m->deck + 1); }
    else { snprintf(big, 32, "NO SONG FITS"); snprintf(small, 64, "Key %s, BPM %s, tempo change up to %d%%", m->keyt[0] ? m->keyt : "?", bpm, m->reach); }
}

const char *brw_mix_why(const mix_fit *f)
{
    static const char *const SAME[] = { [BEST_GENRE] = "SAME GENRE", [BEST_ARTIST] = "SAME ARTIST", [BEST_SET] = "CLOSE IN A SET", [BEST_LIST] = "SAME PLAYLIST" };
    if (f->off || f->beat) return f->off > 0 ? "SHARP" : f->off ? "FLAT" : f->beat == MIX_HALF ? "HALF TIME" : "DOUBLE TIME";
    return f->same ? SAME[f->same] : f->nobpm ? "KEY ONLY" : f->rel == MIX_NOKEY ? "BPM ONLY" : "KEY + BPM";
}

const brw_mix *brw_mix_head(void)
{
    const struct ask *q = &g_shown;
    g_head.wait = g_wait; g_head.song = q->song;
    g_head.deck = q->deck; g_head.plays = q->plays; g_head.other = q->other;
    g_head.keyt[0] = 0;
    if (q->m.key >= 0) xrr_keys_text(q->key, g_head.keyt, sizeof g_head.keyt);
    g_head.bpm = q->m.bpm; g_head.reach = q->m.reach / 100; g_head.mtoff = q->mtoff;
    return &g_head;
}
