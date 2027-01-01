/* songs.c -- ExtendRR: a test on the player looks after its songs (see songs.h).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Why it jumps back and does not load the next song: the jump is one call that beat jump page 4 and gate cue make all the time
 * (Player::setPlayingPosition). The deck never stops, nothing is read from the stick while something is measured, LOAD LOCK does not matter,
 * and it works without a song list. 32 beats at a time, so two songs that are mixed stay together. The beats' length is the song's own BPM.
 *
 * Loading and PLAY are Automix's and Radio's (platform/decks.h, radio/radio.h). Everything that changes something is on the poll
 * thread. While something else works the decks (Automix, a game, ...) nothing is touched, and it says what to switch off.
 */
#include "../../platform/decks.h"
#include "../../platform/media.h"
#include "../../platform/msgask.h"
#include "../../platform/peek.h"
#include "../../ask/playerset.h"
#include "../browse/library.h"
#include "../glide/glide.h"
#include "../hotcue/cue.h"
#include "../radio/radio.h"
#include "need.h"
#include "songs.h"
#include "../../ask/busy.h"
#include "../decks/decks.h"

XRR_MAY_LACK(xrr_automix_on);
XRR_MAY_LACK(xrr_practice_on);
XRR_MAY_LACK(xrr_arcade_on);
XRR_MAY_LACK(xrr_groove_on);
XRR_MAY_LACK(xrr_xd_in_use);

#define LOOK_MS   200
#define SPARE_MS  3000                           /* after a jump back it has so much more to go than was asked for */
#define OVER_MS   1500                           /* so near its end a deck that stands has played its song */
#define PATIENT   3000                           /* a deck without a song is left alone so long; */
#define PATIENT_A 9000                           /* with AUTO PLAY MODE on: the player loads the next one itself */
#define LOAD_MS   10000
#define LOAD_S    5                              /* a load took 0.7 to 5.9 s on the player */
#define TEMPO     600                            /* % x 100, and what counts as changed: as the deck test (dt_player.h) */
#define TEMPO_MIN 500
#define TRIES     4

typedef long (*fn_pe_ch)(void *pe, int ch);
typedef long (*fn_pl_long)(void *pl);
typedef void (*fn_pl_setpos)(void *pl, long pos, int flag);
typedef int  (*fn_master)(void *dj, int ch, int on);

/* ---- how a deck stands ---- */
enum { UNKNOWN = ND_UNKNOWN, PLAYS = ND_PLAYS, LOADS = ND_LOADS, EMPTY = ND_EMPTY, OVER = ND_OVER, STANDS = ND_STANDS };
struct now { int is, master, rate, tuned, kind; int32_t left, total; uint32_t id; };      /* left: real time at this tempo, -1 = it does not end; tuned: master and rate were read */
static void look(int d, struct now *o)
{
    struct rrp_transport t; struct rrp_status st; uint32_t seen, state = 0;
    memset(o, 0, sizeof *o); o->left = -1; o->master = 1;
    int rec = !rrp_deck_rec(d, &state, &o->kind, &o->id), known = !rrp_deck_transport(d, &t, &seen), loops = 0;
    if (rec && state != RRP_DECK_LOADED) o->id = 0;
    if (!rrp_deck_status(d, &st)) { o->tuned = 1; o->master = st.master_tempo; o->rate = st.rate_x100; loops = st.looping; }
    if (known && t.total_ms > 0) {
        o->total = t.total_ms; o->left = t.total_ms > t.elapsed_ms ? t.total_ms - t.elapsed_ms : 0;
        if (o->rate > -9500) o->left = (int32_t)((int64_t)o->left * 10000 / (10000 + o->rate));
    }
    if (rec && state == RRP_DECK_LOADING) o->is = LOADS;
    else if (known && t.playing) { o->is = PLAYS; if (loops) o->left = -1; }
    else if (rec && state != RRP_DECK_LOADED) o->is = EMPTY;
    else if (known) o->is = o->left >= 0 && o->left < OVER_MS ? OVER : STANDS;
}
static int wants(void);
/* Who else works the decks. loads: also those a jump back does not disturb, but another song would */
static int rival(int loads)                      /* ND_ */
{
    if (xrr_automix_on && xrr_automix_on()) return ND_AUTOMIX;
    if (xrr_arcade_on && xrr_arcade_on()) return ND_GAME;
    if (xrr_practice_on && xrr_practice_on()) return ND_PRACTICE;
    if (loads && xrr_groove_on && xrr_groove_on()) return ND_GROOVE;
    return loads && !(wants() & SO_EXTRA) && xrr_xd_in_use && xrr_xd_in_use() ? ND_DECK3 : ND_NOBODY;
}

/* ---- what is known of the player ---- */
static int code_known[3];                        /* 1 yes, -1 no */
static int code(int which)                       /* 0 the jump, 1 PLAY and pause, 2 Master Tempo: 1 = the known code. Asked once */
{
    static const uint32_t BACK[][2] = { { A_PE_GETPOS, PE_GET_W0 }, { A_PE_GETPOS + 4, PE_GET_W1 }, { A_PE_ISSLIPON, PE_GET_W0 }, { A_PE_ISSLIPON + 4, PE_GET_W1 }, { A_PL_SETPOS, PL_SETPOS_W0 }, { A_PL_SETPOS + 4, PL_SETPOS_W1 },
                                        { A_PL_QBPM, PL_QBPM_W0 }, { A_PL_QBPM + 4, PL_QBPM_W1 }, { A_PL_TOTLEN, PL_TOTLEN_W0 }, { A_PL_TOTLEN + 4, PL_TOTLEN_W1 } }, PLAY[][2] = RADIO_WORDS, KEY[][2] = LAUNCH_WORDS, MASTER[][2] = MASTER_WORDS;
    if (code_known[which]) return code_known[which] > 0;
    int ok = which == 0 ? hotcue_words(BACK, (int)(sizeof BACK / sizeof *BACK), "TEST_SONGS_BACK") : which == 1 ? hotcue_words(PLAY, (int)(sizeof PLAY / sizeof *PLAY), "TEST_SONGS_PLAY") && hotcue_words(KEY, (int)(sizeof KEY / sizeof *KEY), "TEST_SONGS_PLAY")
                                                                                    : hotcue_words(MASTER, (int)(sizeof MASTER / sizeof *MASTER), "TEST_SONGS_MASTER");
    code_known[which] = ok ? 1 : -1;
    return ok;
}
/* Where a deck would jump to, to have `need` real ms to go: whole phrases back, to about a quarter of the song, or further if it must be.
 * go = 0: only whether it can. 0 = done, or it can */
static int back(int d, const struct now *n, int32_t need, int go)
{
    void *pl; uint32_t pe = 0;
    if (!code(0) || !(pl = hotcue_player(d)) || rrp_peek_word(PE_CELL, &pe) || !pe || (CALL(fn_pe_ch, A_PE_ISSLIPON)((void *)(uintptr_t)pe, d) & 0xff)) return -1;      /* SLIP: a second place runs along under it */
    long pos = CALL(fn_pe_ch, A_PE_GETPOS)((void *)(uintptr_t)pe, d), len = CALL(fn_pl_long, A_PL_TOTLEN)(pl), q = CALL(fn_pl_long, A_PL_QBPM)(pl) & 0xffff;
    double phrase = q >= 2000 && q <= 99900 ? 32 * 264600000.0 / (double)q : 15 * 44100.0, most = (double)len - (double)(need + SPARE_MS) * 44.1 * (10000 + n->rate) / 10000;
    if (len <= 0 || pos < 0 || most < 0) return -1;
    int k = pos > len / 4 ? (int)((double)(pos - len / 4) / phrase) : 0;
    while ((double)pos - k * phrase > most) k++;
    if ((double)pos < k * phrase) return -1;     /* before its start */
    if (!go || !k) return 0;
    CALL(fn_pl_setpos, A_PL_SETPOS)(pl, (long)((double)pos - k * phrase + .5), 0);
    xrr_log("TEST_SONGS deck %d had %d s to go: %d beats back, %s", d + 1, (int)n->left / 1000, 32 * k, q >= 2000 && q <= 99900 ? "in time" : "it has no BPM");
    return 0;
}

/* ---- which song ---- */
static struct { int kind; uint32_t id; } g_bad[8]; static int g_bads;     /* those the player did not take */
static int is_bad(int kind, uint32_t id) { for (int i = 0; i < 8; i++) if (g_bad[i].id == id && g_bad[i].kind == kind) return 1; return 0; }
static uint32_t songs_there(void)                /* on the lists of both sticks */
{
    uint32_t n = 0;
    pthread_mutex_lock(&g_lib_mx);
    for (int k = 2; k <= 3; k++) { const struct lib *l = brw_lib_of(k); if (l) n += l->n; }
    pthread_mutex_unlock(&g_lib_mx);
    return n;
}
static uint32_t apart(uint32_t a, uint32_t b)    /* in tempo, half and double count as the same */
{
    uint32_t best = UINT32_MAX, x[3] = { a, a * 2, a / 2 };
    for (int i = 0; i < 3; i++) { uint32_t f = x[i] > b ? x[i] - b : b - x[i]; if (f < best) best = f; }
    return best;
}
/* A long one, near the other deck's tempo (nothing there: 125 BPM, so that the second one finds a neighbour). FLAC only if there is nothing else */
static int from_list(int32_t need, const struct now *other, uint32_t bpm, int *kind, uint32_t *id)
{
    uint32_t best = UINT32_MAX, least = (uint32_t)need / 1000 + 45; *id = 0;
    pthread_mutex_lock(&g_lib_mx);
    for (int k = 2; k <= 3; k++) {
        const struct lib *l = brw_lib_of(k);
        for (uint32_t i = 0; l && i < l->n; i++) {
            const struct trk *t = &l->t[i]; const char *p = strrchr(l->pool + t->path, '.');
            if (!t->id || t->secs < least || t->secs > 1800 || is_bad(k, t->id) || (other->id == t->id && other->kind == k)) continue;
            uint32_t far = (t->bpm_x100 ? apart(t->bpm_x100, bpm ? bpm : 12500) : 20000) + (t->secs < 240 ? 2000 : 0) + (p && (p[1] | 32) == 'f' ? 100000 : 0);
            if (far < best) { best = far; *kind = k; *id = t->id; }
        }
    }
    pthread_mutex_unlock(&g_lib_mx);
    return *id != 0;
}

/* ---- the work on a deck, poll thread ---- */
enum { J_NONE, J_STOP, J_PICK, J_LOADS, J_PLAY, J_STARTS, J_TUNE, J_HALT, J_FAILED };
static struct { volatile int st; int tries, asks, kind, other; uint32_t id; long at; } J[2];      /* other: not the song that is on it */
static int g_wants[SO_N], g_yes;                 /* what each holder wants; somebody pushed */
static int32_t g_need; static long g_need_at, g_page_at;
static struct { int master, tempo, soon, no_master, no_tempo; long empty, back, unread; } D[2];  /* what was changed on the deck; the PUSH that stopped it also said that it starts again: 1, 2 = with a load; since when it has no song; its last jump; since when it cannot be read; no_: it was tried, and does not work here */
static struct now N[2];
static int wants(void) { int w = 0; for (int i = 0; i < SO_N; i++) w |= __atomic_load_n(&g_wants[i], __ATOMIC_ACQUIRE); return w; }
static void to(int d, int st, long now) { J[d].at = now; __atomic_store_n(&J[d].st, st, __ATOMIC_RELEASE); }
static void order(int d, int st, int other, long now) { J[d].tries = J[d].asks = J[d].kind = 0; J[d].id = 0; J[d].other = other; to(d, st, now); }
static int pick(int d, int32_t need)
{
    const struct now *own = &N[d], *o = &N[1 - d]; struct rrp_tempo t; uint32_t bpm = o->id && !rrp_deck_tempo(1 - d, &t) ? t.own : 0;

    if (!J[d].other && own->id && own->total > need + 2 * SPARE_MS && !is_bad(own->kind, own->id)) { J[d].kind = own->kind; J[d].id = own->id; return 1; }        /* its own once more */
    if (from_list(need, o, bpm, &J[d].kind, &J[d].id)) return 1;
    if (o->id && o->total > need + 2 * SPARE_MS && !is_bad(o->kind, o->id)) { J[d].kind = o->kind; J[d].id = o->id; return 1; }                        /* no list: the other deck's */
    return 0;
}
static void not_taken(int d, const char *why, long now)
{
    xrr_log("TEST_SONGS deck %d did not take USB%d %u: %s", d + 1, J[d].kind - 1, (unsigned)J[d].id, why);
    g_bad[g_bads & 7].kind = J[d].kind; g_bad[g_bads++ & 7].id = J[d].id; J[d].asks = 0;
    to(d, ++J[d].tries < TRIES ? J_PICK : J_FAILED, now);
}
/* Master Tempo, on the player's message thread, where its key's handler runs too. arg: deck * 2 + on */
static void *on_message_thread(void *arg) { int a = (int)(intptr_t)arg; void *dj = xrr_dj(); if (dj) CALL(fn_master, A_DJ_SETMASTER)(dj, a >> 1, a & 1); return NULL; }
static int master(int d, int on)
{
    if (!xrr_dj() || !code(2)) return -1;
    return rrp_ask("Master Tempo for the test songs", on_message_thread, (void *)(intptr_t)(d * 2 + on), RRP_ASK_MS + (on ? 0 : RRP_LATE)) == RRP_NO_ANSWER ? -1 : 0;
}
static void tune(int d, int w)
{
    if ((w & SO_MASTER) && !N[d].master) { if (!master(d, 1)) { D[d].master = 1; xrr_log("TEST_SONGS deck %d: Master Tempo on", d + 1); } else D[d].no_master = 1; }
    if ((w & SO_TEMPO) && N[d].rate < TEMPO_MIN && N[d].rate > -TEMPO_MIN) {
        if (xrr_glide_use() && xrr_glide_reach(d) >= TEMPO && !xrr_glide_to(d, TEMPO * 100)) { D[d].tempo = 1; xrr_log("TEST_SONGS deck %d: tempo +6 %%", d + 1); } else D[d].no_tempo = 1;
    }
}
static void work(int d, int32_t need, long now)
{
    const struct now *n = &N[d]; int st = J[d].st, rc;
    if (st == J_FAILED) { if (wants() & SO_TWO ? n->is == PLAYS || n->is == LOADS : n->is != PLAYS) to(d, J_NONE, now); return; }              /* somebody has helped */
    if (rival(st != J_HALT)) { to(d, J_NONE, now); return; }
    if (n->is == UNKNOWN && st != J_LOADS && now - J[d].at < 3 * LOAD_MS) return;      /* nothing is done to a deck that cannot be read */
    switch (st) {
    case J_HALT:                                 /* the test needs it stopped, and PUSH said so */
        if (n->is != PLAYS) { xrr_log("TEST_SONGS deck %d is stopped", d + 1); to(d, J_NONE, now); }
        else if (J[d].asks++ > 10 || !code(1) || xrr_radio_press(d, 0)) { xrr_log("TEST_SONGS deck %d cannot be stopped here", d + 1); to(d, J_FAILED, now); }
        break;
    case J_STOP: if (n->is != PLAYS || xrr_radio_press(d, 0)) to(d, J_PICK, now); break;
    case J_PICK:
        if (n->is == LOADS || J[1 - d].st == J_LOADS) { J[d].at = now; break; }              /* one after the other */
        if (n->is == PLAYS) { if (J[d].other && J[d].asks++ < 10) break; to(d, J_TUNE, now); break; }      /* the DJ was quicker, or it does not stop */
        if (!pick(d, need)) { to(d, J_FAILED, now); break; }
        rc = rrp_load_id(d, J[d].kind, J[d].id, NULL);
        if (rc == 1) { J[d].asks = 0; to(d, J_LOADS, now); } else if (rc != -4 || J[d].asks++ > 20) not_taken(d, "refused", now);
        break;
    case J_LOADS:
        if (n->is == LOADS) { if (now - J[d].at > 3 * LOAD_MS) not_taken(d, "it loads and loads", now); }
        else if (n->id == J[d].id && n->kind == J[d].kind && now - J[d].at > 700) { xrr_log("TEST_SONGS deck %d has a song from USB%d", d + 1, n->kind - 1); to(d, J_PLAY, now); }
        else if (n->id && n->id != J[d].id && now - J[d].at > 2000) not_taken(d, "another one is on the deck", now);
        else if (now - J[d].at > LOAD_MS) not_taken(d, "no answer", now);
        break;
    case J_PLAY:
        if (n->is == PLAYS) { to(d, J_TUNE, now); break; }
        if (n->is != STANDS && n->is != OVER) { to(d, J_PICK, now); break; }
        if (n->left >= 0 && n->left < need + SPARE_MS && back(d, n, need, 1)) { J[d].other = 1; not_taken(d, "it is too short", now); break; }
        if (!code(1) || xrr_radio_press(d, 1)) { to(d, J_FAILED, now); xrr_log("TEST_SONGS deck %d: PLAY cannot be pressed here", d + 1); break; }
        to(d, J_STARTS, now);
        break;
    case J_STARTS:
        if (n->is == PLAYS) to(d, J_TUNE, now); else if (now - J[d].at > 2000) to(d, J[d].asks++ < 3 ? J_PLAY : J_FAILED, now);
        break;
    case J_TUNE: tune(d, wants()); xrr_log("TEST_SONGS deck %d plays", d + 1); to(d, J_NONE, now); break;
    default: break;
    }
}
/* a test waits for its next step: what is done without a word */
static void care(int d, int32_t need, long now)
{
    const struct now *n = &N[d];
    if (n->is == PLAYS) D[d].soon = 0;
    else if (D[d].soon && n->is != UNKNOWN && n->is != LOADS && !rival(1)) { const int anew = D[d].soon == 2 || n->is != STANDS; D[d].soon = 0; order(d, anew ? J_PICK : J_PLAY, 0, now); return; }
    if (n->is == PLAYS && n->left >= 0 && n->left < need && now - D[d].back > OVER_MS) { if (!rival(0)) back(d, n, need, 1); D[d].back = now; }
    if (n->is != EMPTY && n->is != OVER) { D[d].empty = 0; return; }
    if (!D[d].empty) D[d].empty = now ? now : 1;
    if (g_yes && !rival(1) && now - D[d].empty > (xrr_autoplay_get() == 1 ? PATIENT_A : PATIENT)) { D[d].empty = 0; order(d, J_PICK, 0, now); }
}
/* ---- the same place again (so_place). Done on the poll thread; asked and answered in one word each ---- */
static int g_place, g_placed;                    /* what is asked for; the answer */
static struct { int kind; uint32_t id; long pos; } P[2];
static int place(int what)
{
    void *pl[2]; uint32_t pe = 0;
    if (rival(0) || !code(0) || rrp_peek_word(PE_CELL, &pe) || !pe) return -1;
    for (int d = 0; d < 2; d++) {
        if (N[d].is != PLAYS || !N[d].id || !(pl[d] = hotcue_player(d)) || (CALL(fn_pe_ch, A_PE_ISSLIPON)((void *)(uintptr_t)pe, d) & 0xff)) return -1;
        if (what == SO_BACK && (N[d].id != P[d].id || N[d].kind != P[d].kind || P[d].pos < 0)) { xrr_log("TEST_SONGS deck %d: no way back to the same place, the song is %s", d + 1, P[d].pos < 0 ? "at no known place" : "another one"); return -1; }
    }
    for (int d = 0; d < 2; d++) {
        if (what == SO_BACK) { CALL(fn_pl_setpos, A_PL_SETPOS)(pl[d], P[d].pos, 0); continue; }
        P[d].pos = CALL(fn_pe_ch, A_PE_GETPOS)((void *)(uintptr_t)pe, d); P[d].id = N[d].id; P[d].kind = N[d].kind;
        if (P[d].pos < 0) return -1;             /* no place that one could go back to: said now, not at the first way back */
    }
    return 1;
}
int so_place(int what)
{
    int said = __atomic_load_n(&g_placed, __ATOMIC_ACQUIRE);
    if (__atomic_load_n(&g_place, __ATOMIC_ACQUIRE) != what) { __atomic_store_n(&g_placed, 0, __ATOMIC_RELEASE); __atomic_store_n(&g_place, what, __ATOMIC_RELEASE); return 0; }
    if (said) __atomic_store_n(&g_place, 0, __ATOMIC_RELEASE);
    return said;
}

static void let_go(void)
{
    for (int d = 0; d < 2; d++) {
        struct now n; look(d, &n);
        if (D[d].tempo) xrr_glide_free(d);
        if (D[d].master && n.master) master(d, 0);
        if (D[d].tempo || D[d].master) xrr_log("TEST_SONGS deck %d: tempo and Master Tempo as before", d + 1);
        to(d, J_NONE, 0);
    }
    memset(D, 0, sizeof D); memset(g_bad, 0, sizeof g_bad); g_bads = g_yes = 0; g_need_at = 0; g_need = 0; __atomic_store_n(&g_place, 0, __ATOMIC_RELEASE);
}
void so_page(void) { long now = xrr_now_ms(); __atomic_store_n(&g_page_at, now ? now : 1, __ATOMIC_RELEASE); }
void so_hold(int who, int w)
{
    static long last; long now = xrr_now_ms(), page; int had = wants();
    __atomic_store_n(&g_wants[who], w, __ATOMIC_RELEASE);
    if (!(w = wants())) { if (had) let_go(); return; }
    if (now - last < LOOK_MS && had) return;
    last = now;
    for (int d = 0; d < 2; d++) {                /* a moment that cannot be read says nothing: it stays as it was, for a second */
        struct now n; look(d, &n);
        if (n.is != UNKNOWN) D[d].unread = 0; else if (!D[d].unread) D[d].unread = now ? now : 1;
        if (n.is != UNKNOWN || now - D[d].unread > 1000) N[d] = n;
    }
    page = __atomic_exchange_n(&g_page_at, 0, __ATOMIC_ACQ_REL);
    if (page && now - page < 4000) so_push();
    int what = __atomic_load_n(&g_place, __ATOMIC_ACQUIRE);
    if (what && !__atomic_load_n(&g_placed, __ATOMIC_ACQUIRE)) __atomic_store_n(&g_placed, place(what), __ATOMIC_RELEASE);
    int32_t need = __atomic_load_n(&g_need, __ATOMIC_ACQUIRE); long asked = __atomic_load_n(&g_need_at, __ATOMIC_ACQUIRE);
    for (int d = 0; d < 2; d++) if (J[d].st) work(d, need, now); else if (asked && now - asked < 1500) care(d, need, now); else D[d].empty = 0;
}
void so_least(int32_t ms) { __atomic_store_n(&g_need, ms, __ATOMIC_RELEASE); }
int so_need(int32_t ms)
{
    struct now n; int r = 1; long now = xrr_now_ms();
    __atomic_store_n(&g_need, ms, __ATOMIC_RELEASE); __atomic_store_n(&g_need_at, now ? now : 1, __ATOMIC_RELEASE);
    for (int d = 0; d < 2; d++) {
        int st = __atomic_load_n(&J[d].st, __ATOMIC_ACQUIRE);
        look(d, &n);
        if (n.is == UNKNOWN) { if (r > 0) r = -1; } else if (n.is != PLAYS || (n.left >= 0 && n.left < ms) || (st && st != J_FAILED)) r = 0;
    }
    return r;
}

int so_left_s(int w)                             /* one deck after the other, as the work is done */
{
    int s = 0; long now = xrr_now_ms();
    for (int d = 0; d < 2; d++) {
        struct now n; int st = __atomic_load_n(&J[d].st, __ATOMIC_ACQUIRE), went = st == J_LOADS ? (int)((now - J[d].at) / 1000) : 0;
        look(d, &n);
        if (n.is == UNKNOWN || !(w & SO_TWO)) continue;
        if (st == J_STOP || st == J_PICK || st == J_LOADS || n.is == LOADS || n.is == EMPTY || n.is == OVER) s += (went < LOAD_S ? LOAD_S - went : 1) + 1;
        else if (n.is == STANDS || (st && st != J_FAILED)) s++;
    }
    return s;
}

/* ---- what is wrong, and in words ---- */
enum { FINE, SILENT, SHORT, NO_MASTER, NO_TEMPO };         /* SHORT and so on: ND_SHORT and so on, one more */
static int wrong(int d, const struct now *n, int w, int32_t need)
{
    if (n->is == UNKNOWN) return FINE;
    if (n->is != PLAYS) return SILENT;
    if (n->left >= 0 && n->left < need && (rival(0) || back(d, n, need, 0))) return SHORT;
    if (!n->tuned) return FINE;
    if ((w & SO_MASTER) && !n->master) return NO_MASTER;
    return (w & SO_TEMPO) && n->rate < TEMPO_MIN && n->rate > -TEMPO_MIN ? NO_TEMPO : FINE;
}
int so_keeps(int d, int32_t ms) { struct now n; look(d, &n); return wrong(d, &n, 0, ms) == FINE; }
static int can_load(const struct now *own, const struct now *other) { return code(1) && (own->id || other->id || songs_there()); }
int so_push(void)
{
    struct now n[2]; int did = 0, w = wants(); long now = xrr_now_ms();
    if (!w || rival(!!(w & SO_TWO))) return 0;
    for (int d = 0; d < 2; d++) { look(d, &n[d]); if (n[d].is == UNKNOWN) n[d] = N[d]; else N[d] = n[d]; }
    if (!(w & SO_TWO)) {                         /* both have to stand still */
        int said = 0;
        for (int d = 0; d < 2 && w & SO_STILL; d++) {
            if (w & SO_LATER && !D[d].soon) { D[d].soon = w & SO_ANEW ? 2 : 1; said = 1; }
            if (n[d].is == PLAYS && J[d].st != J_HALT) order(d, J_HALT, 0, now);
            did |= n[d].is == PLAYS;
        }
        if (w & SO_LATER) g_yes = 1;
        if (did || said) { xrr_log("TEST_SONGS PUSH: both decks stopped%s", w & SO_LATER ? ", two songs start later" : ""); }
        return did;
    }
    for (int d = 0; d < 2; d++) {
        int bad = wrong(d, &n[d], w, g_need);
        if (bad == FINE || n[d].is == LOADS) continue;
        if (J[d].st && J[d].st != J_FAILED) { did = 1; continue; }                   /* it is at it */
        if (bad <= SHORT && !can_load(&n[d], &n[1 - d])) continue;
        order(d, bad == SHORT ? J_STOP : n[d].is == STANDS ? J_PLAY : bad == SILENT ? J_PICK : J_TUNE, bad == SHORT, now);
        did = 1;
    }
    if (did && !g_yes) { g_yes = 1; xrr_log("TEST_SONGS PUSH: they may be loaded and started"); }
    if (did) memset(g_bad, 0, sizeof g_bad);
    return did;
}
int so_still(void) { return rrp_deck_may_play(0) + rrp_deck_may_play(1); }
static int why(void)                             /* no song can be loaded by the test */
{
    const int a = rrp_media_state(2), b = rrp_media_state(3);
    return !code(1) ? ND_WHY_NO_PLAY : a == RRP_STICK_LIBRARY || b == RRP_STICK_LIBRARY ? ND_WHY_NOT_READ : a == RRP_STICK_NONE && b == RRP_STICK_NONE ? ND_WHY_NO_STICK : ND_WHY_NO_SONGS;
}
int so_say(struct so_say *o, int w)              /* what is found here goes to the table in need.c, and the words come from there */
{
    static const int8_t DOES[] = { [J_NONE] = ND_NOTHING, [J_STOP] = ND_LOADING, [J_PICK] = ND_LOADING, [J_LOADS] = ND_LOADING, [J_PLAY] = ND_STARTING, [J_STARTS] = ND_STARTING, [J_TUNE] = ND_STARTING, [J_HALT] = ND_STOPPING, [J_FAILED] = ND_FAILED };
    struct now n[2]; struct nd_in in; const int32_t need = __atomic_load_n(&g_need, __ATOMIC_ACQUIRE);
    memset(&in, 0, sizeof in); in.wants = w; in.why = (int8_t)why();
    in.who = (int8_t)rival(w & SO_TWO ? 1 : 0);
    for (int d = 0; d < 2; d++) look(d, &n[d]);
    for (int d = 0; d < 2; d++) {
        struct nd_deck *k = &in.d[d]; const int bad = wrong(d, &n[d], w, need), st = __atomic_load_n(&J[d].st, __ATOMIC_ACQUIRE);
        k->is = (int8_t)n[d].is; k->wrong = bad > SILENT ? (int8_t)(bad - 1) : n[d].is == STANDS && n[d].total > 0 && n[d].total < need ? ND_SHORT : ND_FINE; k->does = DOES[st];
        if (st == J_NONE && w & SO_TWO && n[d].is != PLAYS && (D[d].soon || (g_yes && !rival(1) && (n[d].is == EMPTY || n[d].is == OVER) && can_load(&n[d], &n[1 - d])))) k->does = ND_SOON;
        k->can = (int8_t)((code(1) ? ND_CAN_START | ND_CAN_STOP : 0) | (can_load(&n[d], &n[1 - d]) ? ND_CAN_LOAD : 0) | (code(2) && !D[d].no_master ? ND_CAN_MASTER : 0) | (!D[d].no_tempo && xrr_glide_reach(d) >= TEMPO ? ND_CAN_TEMPO : 0));
    }
    return nd_say(o, &in);
}
