/* host_radio_test.c -- ExtendRR: host test of the songs of RR Radio and Automix: what comes next (automix/automix_song.c on
 * radio_lib.c and radio_pick.c), Radio's page in the menu (radio_rows.c), and what radio.c does for the engine. The songs are
 * made up, sticks come and go. When a song is loaded and mixed is host_automix_test.c and host_automixmod_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/core/xrr.h"
static void t_play(void *dj, int ch, int a, int b, int c, int e);
static int  t_pause(void *dj, int ch, int a, int b, int c);
static int  t_isplaying(const void *dj, int ch);
#undef A_DJ_PLAY
#undef A_DJ_PAUSE
#undef A_DJ_ISPLAYING
#define A_DJ_PLAY t_play
#define A_DJ_PAUSE t_pause
#define A_DJ_ISPLAYING t_isplaying
#include "../src/mods/automix/auto_way.h"
#include "../src/mods/radio/radio.c"
#include "../src/mods/automix/automix_song.c"
#include "../src/mods/setlist/history.h"
static uint32_t s_rnd = 1;
static uint32_t rnd(uint32_t n) { s_rnd ^= s_rnd << 13; s_rnd ^= s_rnd >> 17; s_rnd ^= s_rnd << 5; return n ? s_rnd % n : s_rnd; }

static int checks, failures;
#define CHECK(c, ...) do { int ok_ = !!(c); checks++; failures += !ok_; printf(ok_ ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)

/* ------------------------------ the core and the player ------------------------------ */
static pthread_mutex_t p_mx = PTHREAD_MUTEX_INITIALIZER;             /* D, the settings, the queue: the threads part */
static _Atomic long T = 100000;
static _Atomic int p_quiet;
static char p_log[400][200]; static int p_nlog;
long xrr_now_ms(void) { return T; }
void xrr_log(const char *f, ...) { va_list a; va_start(a, f); pthread_mutex_lock(&p_mx); if (!p_quiet) vsnprintf(p_log[p_nlog++ % 400], 200, f, a); pthread_mutex_unlock(&p_mx); va_end(a); }
static int log_has(const char *t) { int n = 0; for (int i = 0; i < 400 && i < p_nlog; i++) n += strstr(p_log[i], t) != NULL; return n; }
void xrr_thread_tag(const char *t, const char *n) { (void)t; (void)n; }
static struct { char key[24], val[24]; } p_set[12]; static int p_nset, p_full;
static const char *cfg(const char *k) { for (int i = 0; i < p_nset; i++) if (!strcmp(p_set[i].key, k)) return p_set[i].val; return NULL; }
int xrr_cfg(const char *k, char *o, size_t n) { pthread_mutex_lock(&p_mx); const char *v = cfg(k); if (v) snprintf(o, n, "%s", v); pthread_mutex_unlock(&p_mx); return v != NULL; }
int xrr_cfg_on(const char *k, int def) { char v[24]; return xrr_cfg(k, v, sizeof v) ? !strcmp(v, "on") : def; }
int xrr_cfg_set(const char *k, const char *v)
{
    if (p_full || strlen(v) > 23) return -1;
    pthread_mutex_lock(&p_mx);
    int i = 0; while (i < p_nset && strcmp(p_set[i].key, k)) i++;
    strcpy(p_set[i].key, k); strcpy(p_set[i].val, v); if (i == p_nset) p_nset++;
    pthread_mutex_unlock(&p_mx);
    return 0;
}
int xrr_mods_on(void) { return xrr_cfg_on("mods", 1); }
static uint32_t p_wrong;                                             /* this word is another one */
int rrp_peek(uint32_t a, void *o, size_t n)
{
    static const uint32_t W[][2] = RADIO_WORDS, L[][2] = LAUNCH_WORDS; uint32_t w = 0;
    if (n == 1) { *(uint8_t *)o = 0; return 0; }
    if (a == 0x2000 + PI_DJ) w = 0x1000;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) if (W[i][0] == a) w = W[i][1];
    for (unsigned i = 0; i < sizeof L / sizeof *L; i++) if (L[i][0] == a) w = L[i][1];
    if (a == p_wrong) w ^= 1;
    memcpy(o, &w, 4);
    return 0;
}
void *xrr_dj(void) { return (void *)0x1000; }
int rrp_deck_innards(int d, uint32_t *pl, uint32_t *inn) { (void)d; *pl = *inn = 0x2000; return 0; }


/* --------------------------------- two decks -------------------------------- */
static struct { uint32_t st, id; int kind, plays; } D[2];
static int p_plays, p_pauses, p_wrongs, p_started, p_no_engine, p_runs;
static void t_play(void *dj, int d, int a, int b, int c, int e) { p_wrongs += dj != (void *)0x1000 || a || b != 1 || c || e != 1 || D[d].plays; p_plays++; D[d].plays = 1; }
static int  t_pause(void *dj, int d, int a, int b, int c) { p_wrongs += dj != (void *)0x1000 || a != 1 || b != 1 || c || !D[d].plays; p_pauses++; D[d].plays = 0; return 0; }
static int  t_isplaying(const void *dj, int d) { (void)dj; return D[d].plays; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { pthread_mutex_lock(&p_mx); *st = D[d].st; *kind = D[d].kind; *id = D[d].id; pthread_mutex_unlock(&p_mx); return 0; }
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { *seen = 0; pthread_mutex_lock(&p_mx); o->playing = D[d].plays; pthread_mutex_unlock(&p_mx); return 0; }
int xrr_automix_start(void) { p_started++; return p_no_engine ? -1 : 0; }
int xrr_automix_deck(int d) { (void)d; return __atomic_load_n(&p_runs, __ATOMIC_RELAXED); }
const char *xrr_automix_help(int radio) { return radio ? "On: mixing" : NULL; }
void xrr_keys_text(const char *k, char *o, size_t n) { snprintf(o, n, "%s", k); }

/* ---------------------------------- the sticks ---------------------------------- */
struct lib *g_lib[MAX_LIBS]; pthread_mutex_t g_lib_mx = PTHREAD_MUTEX_INITIALIZER; volatile unsigned g_lib_gen;
const struct lib *brw_lib_of(int kind) { for (int i = 0; i < MAX_LIBS; i++) if (g_lib[i] && g_lib[i]->kind == kind) return g_lib[i]; return NULL; }
int brw_lib_find(const struct lib *l, uint32_t id) { return id >= 100 && id - 100 < l->n ? (int)(id - 100) : -1; }
static int p_n[4];                                                   /* songs per stick, for the player */
static int lib_has(int kind, uint32_t id) { return id >= 100 && (int)id - 100 < p_n[kind]; }
int xrr_browse_track(int kind, uint32_t id, char *t, char *a, size_t cap)
{
    int rc = -1; pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind); int i = l ? brw_lib_find(l, id) : -1;
    if (i >= 0) { snprintf(t, cap, "%s", l->pool + l->t[i].title); snprintf(a, cap, "%s", l->pool + l->t[i].artist); rc = 0; }
    pthread_mutex_unlock(&g_lib_mx); return rc;
}
size_t brw_font_text(char *o, size_t cap, const char *u, size_t n) { size_t k = n < cap - 1 ? n : cap - 1; memcpy(o, u, k); o[k] = 0; return k; }
static uint32_t txt(struct lib *l, const char *t) { size_t n = strlen(t) + 1; if (l->used + n > l->cap) l->pool = realloc(l->pool, l->cap = (l->used + n) * 2); memcpy(l->pool + l->used, t, n); l->used += n; return (uint32_t)(l->used - n); }
/* n songs, numbers from 100; three playlists of its first songs and a folder. odd: nonsense in every field */
static struct lib *stick_of(int kind, uint32_t n, int odd)
{
    struct lib *l = calloc(1, sizeof *l); char t[600];
    static const char *const G[] = { "Techno", "House", "Drum & Bass", "Deep House", "" };
    l->kind = kind; l->n = n; l->t = calloc(n + 1, sizeof *l->t); txt(l, "");
    for (uint32_t i = 0; i < n; i++) {
        struct trk *k = &l->t[i]; int g = (int)(i / 10 % 5);
        k->id = 100 + i;
        snprintf(t, sizeof t, "Song %u of USB%d", (unsigned)i, kind - 1); k->title = txt(l, t);
        snprintf(t, sizeof t, "Artist %u", (unsigned)(i * 7919 % (n / 6 + 9))); k->artist = txt(l, t);
        snprintf(t, sizeof t, "/Contents/%u/song%u.mp3", (unsigned)(i / 30), (unsigned)i); k->path = txt(l, t);
        k->genre = txt(l, G[g]); k->bpm_x100 = g == 2 ? 17000 + rnd(6) * 100 : 12000 + rnd(120) * 10; k->keyn = (uint8_t)(1 + rnd(24)); k->rating = (uint8_t)(i % 4 ? 0 : 5); k->plays = i % 3 == 0;
        if (odd) {
            size_t m = rnd(500); for (size_t c = 0; c < m; c++) t[c] = (char)(1 + rnd(255)); t[m] = 0;
            uint32_t at = txt(l, t);
            k->title = rnd(3) ? at : 0; k->artist = rnd(3) ? at : 0; k->genre = rnd(2) ? at : 0; k->path = rnd(3) ? at : 0; k->bpm_x100 = rnd(4) ? rnd(0) : rnd(30000); k->keyn = (uint8_t)rnd(26); k->rating = (uint8_t)rnd(256); k->plays = (uint16_t)rnd(0);
        }
    }
    l->pl = calloc(5, sizeof *l->pl); l->np = 5; l->pl_trk = calloc(3 * 40 + 4, sizeof *l->pl_trk); uint32_t at = 0;
    for (uint32_t i = 0; i < 5; i++) {
        struct pls *p = &l->pl[i]; p->id = 7 + i; snprintf(t, sizeof t, "List %u", (unsigned)i); p->name = txt(l, t); p->folder = i == 3; p->first = at;
        for (uint32_t k = 0; i < 3 && n && k < 40; k++) { l->pl_trk[at++] = odd ? rnd(n) : (i * 50 + k) % n; p->cnt++; }
    }
    return l;
}
static void insert(int kind, struct lib *l)                          /* NULL = pulled */
{
    pthread_mutex_lock(&g_lib_mx);
    struct lib *o = g_lib[kind]; g_lib[kind] = l; __atomic_add_fetch(&g_lib_gen, 1, __ATOMIC_RELEASE);      /* browse.c: a plain ++ of this volatile word, under the same lock. One word on ARM: an old number only means a look later */
    if (o) { free(o->hist); free(o->hist_trk); free(o->t); free(o->pl); free(o->pl_trk); free(o->pool); free(o); }
    pthread_mutex_unlock(&g_lib_mx);
    pthread_mutex_lock(&p_mx); p_n[kind] = l ? (int)l->n : 0; pthread_mutex_unlock(&p_mx);
}

/* ---------------------------- UP NEXT, HISTORY, the line --------------------------- */
static upnext_song q_s[8]; static int q_n; static unsigned q_gen; static int q_taken;
int xrr_upnext_first(upnext_song *s) { int rc = 0; pthread_mutex_lock(&p_mx); for (int i = 0; i < q_n && !rc; i++) if (lib_has(q_s[i].kind, q_s[i].id) && !(D[0].id == q_s[i].id && D[0].kind == q_s[i].kind) && !(D[1].id == q_s[i].id && D[1].kind == q_s[i].kind)) { *s = q_s[i]; rc = 1; } pthread_mutex_unlock(&p_mx); return rc; }
int xrr_upnext_take(unsigned nr) { int rc = 0; pthread_mutex_lock(&p_mx); for (int i = 0; i < q_n; i++) if (q_s[i].nr == nr) { memmove(q_s + i, q_s + i + 1, (size_t)(--q_n - i) * sizeof *q_s); q_gen++; q_taken++; rc = 1; break; } pthread_mutex_unlock(&p_mx); return rc; }
unsigned xrr_upnext_changed(void) { pthread_mutex_lock(&p_mx); unsigned g = q_gen; pthread_mutex_unlock(&p_mx); return g + __atomic_load_n(&g_lib_gen, __ATOMIC_ACQUIRE); }
static void queue(int kind, uint32_t id) { static unsigned nr; pthread_mutex_lock(&p_mx); q_s[q_n++] = (upnext_song){ ++nr, kind, id }; q_gen++; pthread_mutex_unlock(&p_mx); }
static struct xrr_played h_s[4]; static int h_n;
int xrr_history(struct xrr_played *o, int cap) { (void)cap; memcpy(o, h_s, sizeof h_s); return h_n; }

static int t_out; int rrp_media_state(int kind) { return t_out >> kind & 1 ? RRP_STICK_NONE : RRP_STICK_LIBRARY; }        /* a stick that is out, while its list is still there: kind's bit */
/* ------------------------------- the engine, as far as songs go ------------------------------- */
static struct am_song g_next; static int g_on;           /* the deck that is heard */
static void put(int d, int kind, uint32_t id) { pthread_mutex_lock(&p_mx); D[d].st = 18; D[d].kind = kind; D[d].id = id; D[d].plays = 0; pthread_mutex_unlock(&p_mx); }
static void plays(int d, int by_hand) { D[d].plays = 1; D[!d].plays = 0; g_on = d; am_plays(d, D[d].kind, D[d].id, 600, by_hand); }
static int  next(void) { am_songs(D[g_on].kind); return am_next(&g_next, 600, 0); }
static void change(void) { put(!g_on, g_next.kind, g_next.id); for (int i = 0; i < q_n; i++) if (q_s[i].nr == g_next.wish) { xrr_upnext_take(g_next.wish); break; } plays(!g_on, 0); }        /* the next one plays now; what was a wish has been played */
static void page(void) { for (int r = 0; r < RR_ROWS; r++) xrr_radio_choices(r); }
/* a new evening: USB1 with n songs, song id plays on deck d */
static void start(uint32_t n, int d, uint32_t id, int radio)
{
    am_songs_free(); memset(&g_past, 0, sizeof g_past); q_n = 0; p_runs = 1; if (p_n[2] != (int)n) insert(2, stick_of(2, n, 0));
    memset(D, 0, sizeof D); D[0].st = D[1].st = 1; put(d, 2, id); am_by(radio); xrr_cfg_set("radio", radio ? "on" : "off"); xrr_cfg_set("automix", radio ? "off" : "on"); plays(d, 1);
}
#include "radio_cases.h"
