/* autoplay.c -- ExtendRR: AUTO PLAY MODE goes on in our own song list too.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's setting UTILITY > AUTO PLAY MODE loads the next song on the same deck when a song ends:
 * the track number the song was loaded with, plus one, in the list it came from. A song loaded by id
 * (our browser) has no list there (rrp_rec_byid), so the player stops there. This module only answers that one
 * question, and only for such a song: ui::DbProxy::reqLoadNext is the single caller of
 * db::DbIF::request_NextTrackChange (rr108.h "autoplay"), and that call comes to us first. Whether
 * the song ended, whether the setting is on and what a loaded song does stay the player's business.
 *
 *   - The song on the deck is the one our list says, and it was loaded by id: we ask for the next one
 *     with the browser's own load by id and answer "no next song". The player then shows END until
 *     the load arrives, exactly as when a person presses LOAD there. (Answering "coming" would make
 *     it hold back the deck's keys until a load arrives, and a load that is refused never does.)
 *   - Anything else (the player's own list, the last song, a stick that is gone, a refusal): the
 *     player's own function runs, as stock.
 *   - LOAD LOCK lets a load through at the end of a song only once the player's other task has noted
 *     the end (*unconfirmed* which is first), so a load that was not taken is asked for once more
 *     after AGAIN_MS, if the deck still stands where it stood.
 *   - Never a song that another deck has, deck 3 included (next_free): the next one in the list that is free.
 *     And one load after the other: a deck that ends while the other one's song is still on its way waits for
 *     that. In test14 both decks got the same song twice that way (HW, 2026-12-26); INSTANT DOUBLES then puts the
 *     second one at the place of the first, so they run in time and end together.
 *   - What the other deck does is not asked: the player's own AUTO PLAY MODE does not ask either (CODE,
 *     onEndOfTrack and request_NextTrackChange know one deck only), so a deck goes on while the other one plays.
 *
 * TRACK > and TRACK < (track_keys.c) go through the same list, also to the songs above the one that was loaded: a song loaded by id
 * has no list for the player, whose own keys then load nothing.
 *
 * The list is a copy made at LOAD: turning on in the browser changes nothing. Setting autoplay = on
 * (default) installs the one patch; the menu row (xrr_autoplay_get / _set) needs no patch.
 * Threads: the question comes on the player's message thread, the list from the menu thread, a gone
 * stick from the browse worker, the checks from the poll thread: one lock, never held for long.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/msgask.h"
#include "../../platform/peek.h"
#include "../decks/decks.h"
#include "autoplay.h"
#include "acue.h"
#include "../../ask/playerset.h"
#include "../../ask/rows.h"
#include "../../ask/busy.h"

XRR_MAY_LACK(xrr_load_locked);               /* ask/menu.h */
XRR_MAY_LACK(xd_get);  /* ../decks/decks.h: deck 3's song */

#define AGAIN_MS 1500                    /* an accepted load shows within 0.31 s (d18), a refused one never */
#define LOCK_MS 100                      /* with LOAD LOCK on: so long after the end the player has noted it, too (seen: 37 ms) */
#define GIVE_UP_MS 10000
#define START_MS 2000                    /* TRACK < later in the song goes to its start, which is the player's */
#define SONGS (AP_PREV + 1 + AP_NEXT)

struct ap_list {
    int n, at, from;                     /* songs; the one that should be on the deck; the one that was loaded. n 0 = no list */
    int asked;                           /* index asked for + 1 (0 = none), tries so far, when, and where the deck stood */
    int tries; long ms; int32_t stood;   /* tries 0: put off. LOAD LOCK is on and the deck runs, or the other deck's song is on its way */
    int bad;                             /* songs in a row that the player had no file for */
    int step; long step_ms;              /* TRACK > / <: the index wanted + 1, and since when */
    uint8_t kind[SONGS]; uint32_t id[SONGS];       /* kind 0 = its stick is gone */
};
static struct ap_list g_l[2];
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static int g_on, g_hook, g_steps;        /* the list goes on (setting autoplay); the player asks us; a TRACK key waits for xrr_autoplay_go */
XRR_MAY_LACK(xrr_automix_brings);          /* ../automix/automix.h */
XRR_MAY_LACK(xrr_automix_deck);

/* ------------------------------ the setting ------------------------------- */
typedef void (*fn_set)(int on);

int xrr_autoplay_words(const uint32_t (*c)[2], int n, const char *what)
{
    for (int i = 0; i < n; i++) {
        uint32_t w = 0;
        if (!rrp_peek(c[i][0], &w, 4) && w == c[i][1]) continue;
        xrr_log("AUTOPLAY_REFUSED %s: the word at 0x%lx is %08lx, not %08lx", what, (unsigned long)c[i][0], (unsigned long)w, (unsigned long)c[i][1]);
        return 0;
    }
    return 1;
}
static int setting_known(void)
{
    static const uint32_t C[][2] = { AP_SETTING_CODE };
    static int known;                    /* 1 yes, -1 no: the code does not change while it runs */
    if (!known) known = xrr_autoplay_words(C, (int)(sizeof C / sizeof *C), "the setting") ? 1 : -1;
    return known > 0;
}
/* ui::Settings keeps {id, ..., value} entries sorted by id; the player searches them the same way */
int xrr_player_setting(int want, int *value)
{
    uint32_t s = 0, vt = 0, arr = 0, n = 0;
    if (!setting_known() || rrp_peek(AP_SETTINGS_CELL, &s, 4) || s < 0x1000 || rrp_peek(s, &vt, 4) || vt != AP_SETTINGS_VPTR ||
        rrp_peek(s + AP_SET_ARRAY, &arr, 4) || rrp_peek(s + AP_SET_COUNT, &n, 4) || n > 1000 || (n && arr < 0x1000)) return -1;
    for (uint32_t lo = 0, hi = n; lo < hi; ) {
        uint32_t mid = (lo + hi) / 2, e = arr + mid * AP_SET_STRIDE; int32_t id = 0, v = 0;
        if (rrp_peek(e, &id, 4)) return -1;
        if (id == want) { if (rrp_peek(e + AP_SET_VALUE, &v, 4)) return -1; *value = v; return 1; }
        if (id < want) lo = mid + 1; else hi = mid;
    }
    return 0;
}
int xrr_autoplay_get(void)
{
    int v, r = xrr_player_setting(AP_SET_ID, &v);
    return r <= 0 ? r : v == AP_SET_ON ? 1 : v == AP_SET_OFF ? 0 : -1;       /* never changed: the player reads that as off */
}
static void *set_it(void *arg)           /* message thread. ON takes AUTO CUE from both decks: acue.c gives it back at OFF */
{
    int on = arg != NULL, was = xrr_autoplay_get(), acue = xrr_acue_decks();
    CALL(fn_set, A_UI_SET_AUTOPLAY)(on);
    if (was == !on && xrr_autoplay_get() == on) xrr_acue_switched(on, acue);
    return NULL;
}
int xrr_autoplay_set(int on)
{
    if (!setting_known()) return -1;
    rrp_ask("AUTOPLAY", set_it, on ? (void *)&g_on : NULL, RRP_ASK_MS);        /* whether it was done is read back */
    int now = xrr_autoplay_get();
    xrr_log("AUTOPLAY_SET %s in the MODS menu: the player's setting is now %s", on ? "ON" : "OFF", now < 0 ? "not readable" : now ? "ON" : "OFF");
    return now == !!on ? 0 : -1;
}

/* ------------------------------- the list --------------------------------- */
void xrr_autoplay_from(int deck, int kind, uint32_t id)
{
    if (!g_on || (unsigned)deck > 1) return;
    pthread_mutex_lock(&g_mx);
    struct ap_list *l = &g_l[deck];
    l->n = 1; l->at = l->from = l->asked = l->step = l->bad = 0; l->kind[0] = (uint8_t)kind; l->id[0] = id;
    pthread_mutex_unlock(&g_mx);
}
int xrr_autoplay_then(int deck, int kind, uint32_t id)
{
    if (!g_on || (unsigned)deck > 1) return 0;
    pthread_mutex_lock(&g_mx);
    struct ap_list *l = &g_l[deck];
    int ok = l->n > 0 && l->n <= l->from + AP_NEXT && l->n < SONGS;
    if (ok) { l->kind[l->n] = (uint8_t)kind; l->id[l->n++] = id; }
    pthread_mutex_unlock(&g_mx);
    return ok;
}
void xrr_autoplay_here(int deck)
{
    if (!g_on || (unsigned)deck > 1) return;
    pthread_mutex_lock(&g_mx);
    if (g_l[deck].n) g_l[deck].at = g_l[deck].from = g_l[deck].n - 1;
    pthread_mutex_unlock(&g_mx);
}
void xrr_autoplay_drop(int kind)
{
    if (kind <= 0) return;
    pthread_mutex_lock(&g_mx);
    for (int d = 0; d < 2; d++) for (int i = 0; i < g_l[d].n; i++) if (g_l[d].kind[i] == kind) g_l[d].kind[i] = 0;
    pthread_mutex_unlock(&g_mx);
}

/* The deck's load record against the list. 1 = song at, loaded by id and not loading; 2 = the one asked for has arrived;
 * 3 = one of these two is loading now, if loads is asked for (else 0) */
static int where_(const struct ap_list *l, int deck, int loads)
{
    uint8_t r[RRP_REC_BYTES]; struct { unsigned state, load, mid, id; } v;
    if (!l->n || rrp_deck_rec_raw(deck, r)) return 0;
    memcpy(&v, r, sizeof v);
    if ((v.state == RRP_DECK_LOADING && !loads) || rrp_deck_bare(v.state) || !rrp_rec_byid(r)) return 0;       /* loading, empty, unloaded; from the player's list */
    int to = l->asked - 1, is = 0;
    if (to >= 0 && l->kind[to] && r[9] == l->kind[to] && v.id == l->id[to]) is = 2;
    else if (l->kind[l->at] && r[9] == l->kind[l->at] && v.id == l->id[l->at]) is = 1;
    return is && v.state == RRP_DECK_LOADING ? 3 : is;
}
static int where(const struct ap_list *l, int deck) { return where_(l, deck, 0); }
static int no_file(int deck)                                     /* taken, but the player has no such file: 19 (seen after a stick came back) */
{
    uint8_t r[RRP_REC_BYTES]; unsigned st = 0;
    if (!rrp_deck_rec_raw(deck, r)) memcpy(&st, r, sizeof st);
    return st == RRP_DECK_NO_FILE;
}
static void arrived(struct ap_list *l, int deck)
{
    l->at = l->asked - 1; l->asked = 0;
    xrr_log("AUTOPLAY deck %d: song %d of %d of our list is loaded", deck + 1, l->at + 1, l->n);
}
static int ask(struct ap_list *l, int deck, int next)
{
    struct rrp_transport t; uint32_t seen;
    int rc = rrp_load_id(deck, l->kind[next], l->id[next], "next in the list");
    if (rc != 1) return 0;
    if (l->asked != next + 1) l->tries = 0;
    l->asked = next + 1; l->tries++; l->ms = xrr_now_ms();
    l->stood = rrp_deck_transport(deck, &t, &seen) ? -1 : t.elapsed_ms;
    return 1;
}

/* The song is on that deck, or on its way there. Deck 2 here is deck 3 */
static int on_deck(int d, int kind, uint32_t id)
{
    uint8_t r[RRP_REC_BYTES]; struct { unsigned state, load, mid, id; } v; int k; uint32_t i;
    if (d == 2) { struct xd_info x; return xd_get && !xd_get(0, &x) && x.state > XD_EMPTY && x.kind == kind && x.id == id; }
    if (rrp_load_asked(d, &k, &i) && k == kind && i == id) return 1;
    if (rrp_deck_rec_raw(d, r)) return 0;
    memcpy(&v, r, sizeof v);
    return !rrp_deck_bare(v.state) && r[9] == kind && v.id == id;
}
/* The next song of this deck's list that no other deck has; -1 = there is none. *has: the deck that has the one it would have been, + 1; 0 = none does */
static int next_free(const struct ap_list *l, int deck, int *has)
{
    *has = 0;
    for (int i = l->at + 1; i < l->n; i++) {
        int d = 0;
        if (!l->kind[i]) continue;                               /* its stick is gone */
        while (d < 3 && (d == deck || !on_deck(d, l->kind[i], l->id[i]))) d++;
        if (d == 3) return i;
        if (!*has) *has = d + 1;
    }
    return -1;
}
static int on_its_way(int deck) { return g_l[deck].asked && g_l[deck].tries && where_(&g_l[deck], deck, 1); }      /* a hand loaded another one there: it is not */
static int locked(void) { return xrr_load_locked && xrr_load_locked() == 1; }
static int runs_locked(int deck)                                 /* LOAD LOCK is on and the deck has not come to its stand: the player would refuse */
{
    return locked() && rrp_deck_may_play(deck);
}
/* The song ended here: the next one. 1 = asked for, or put off until autoplay_poll looks again; 0 = there is none, or the player refused.
 * With LOAD LOCK on never at once: the deck stands a moment before the player has noted the end, and it would refuse with a message.
 * late = LOAD LOCK had its time: a deck that never says it stands is asked all the same */
static int go_on(struct ap_list *l, int deck, int late)
{
    struct rrp_transport t; uint32_t seen; int has, next = next_free(l, deck, &has), waits = on_its_way(!deck);
    if (next < 0) {
        if (has) xrr_log("AUTOPLAY deck %d: deck %d has the last song of our list, nothing is loaded", deck + 1, has);
        else xrr_log("AUTOPLAY deck %d: that was the last song of our list", deck + 1);
        l->asked = 0;
        return 0;
    }
    if (waits || (!late && locked())) {
        if (waits && !l->asked) xrr_log("AUTOPLAY deck %d: its song ended too; first deck %d gets its song", deck + 1, !deck + 1);
        l->asked = next + 1; l->tries = 0; l->ms = xrr_now_ms(); l->stood = rrp_deck_transport(deck, &t, &seen) ? -1 : t.elapsed_ms;
        return 1;
    }
    if (!ask(l, deck, next)) { l->asked = 0; return 0; }
    if (has) xrr_log("AUTOPLAY deck %d: deck %d has the next song of our list, so it is song %d of %d", deck + 1, has, next + 1, l->n);
    return 1;
}

/* ---------------------------- TRACK > and < ------------------------------ */
int xrr_autoplay_step(int deck, int by)
{
    struct rrp_transport t; uint32_t seen; int keep = 0;
    if (!g_on || (unsigned)deck > 1) return 0;
    pthread_mutex_lock(&g_mx);
    struct ap_list *l = &g_l[deck];
    int w = where_(l, deck, 1);
    if (w == 2) { arrived(l, deck); w = 1; }
    if (w == 1 && by < 0 && !l->asked && !l->step && !rrp_deck_transport(deck, &t, &seen) && t.elapsed_ms > START_MS) w = 0;
    if (w) {
        int to = l->step ? l->step - 1 : l->asked ? l->asked - 1 : l->at;
        do to += by; while (to >= 0 && to < l->n && !l->kind[to]);
        keep = l->step || l->asked;                              /* past the end while one is on its way: that one it is */
        if (to >= 0 && to < l->n) { l->step = to + 1; l->step_ms = xrr_now_ms(); keep = 1; __atomic_store_n(&g_steps, 1, __ATOMIC_RELAXED); }
    }
    pthread_mutex_unlock(&g_mx);
    return keep;
}
void xrr_autoplay_go(void)
{
    if (!__atomic_load_n(&g_steps, __ATOMIC_RELAXED)) return;
    pthread_mutex_lock(&g_mx);
    __atomic_store_n(&g_steps, 0, __ATOMIC_RELAXED);
    for (int d = 0; d < 2; d++) {
        struct ap_list *l = &g_l[d];
        if (!l->step) continue;
        long now = xrr_now_ms();
        int w = where_(l, d, 1);
        if (w == 2) { arrived(l, d); w = 1; }
        if (w == 3 || (w && l->asked && now - l->ms < AGAIN_MS)) { if (now - l->step_ms > GIVE_UP_MS) l->step = 0; else __atomic_store_n(&g_steps, 1, __ATOMIC_RELAXED); continue; }       /* one is on its way: after it */
        int to = l->step - 1;
        l->step = 0;
        if (!w || (to == l->at && !l->asked)) continue;          /* another song came; or there and back again */
        xrr_log("TRACK_KEY deck %d: to song %d of %d of our list%s", d + 1, to + 1, l->n, ask(l, d, to) ? "" : ", but the load was refused");
    }
    pthread_mutex_unlock(&g_mx);
}

/* In place of the one call of request_NextTrackChange (message thread): a song ended and AUTO PLAY MODE is on */
typedef int (*fn_next)(void *db, int deck);
static int next_song(void *db, int deck_)
{
    int deck = deck_ != 0, done = 0;
    if (!xrr_cfg_on("mods", 1)) return CALL(fn_next, A_DB_NEXT)(db, deck_);       /* All mods is off in the menu */
    if (xrr_automix_brings && xrr_automix_brings()) return -1;      /* RR Radio or AUTOMIX brings the next song. If they only wait, it goes on here */
    if (!g_on) return CALL(fn_next, A_DB_NEXT)(db, deck_);
    pthread_mutex_lock(&g_mx);
    struct ap_list *l = &g_l[deck];
    int w = where(l, deck);
    if (w == 2) { arrived(l, deck); w = 1; }
    if (w) done = l->asked || go_on(l, deck, 0);                  /* asked already, not here yet: poll looks after it */
    pthread_mutex_unlock(&g_mx);
    return done ? -1 : CALL(fn_next, A_DB_NEXT)(db, deck_);
}

/* Put off: now? Not while the other deck's song is on its way (that one gives up by itself), and not when a hand took the deck back meanwhile */
static void look_again(struct ap_list *l, int deck, long el)
{
    struct rrp_transport t; uint32_t seen; int known = !rrp_deck_transport(deck, &t, &seen);
    if (xrr_autoplay_get() != 1 || (known && t.elapsed_ms < l->stood)) {
        xrr_log("AUTOPLAY deck %d: %s, the deck stays as it is", deck + 1, xrr_autoplay_get() == 1 ? "it was moved while it waited" : "AUTO PLAY MODE went off while it waited");
        l->asked = 0;
    } else if (on_its_way(!deck)) l->ms = xrr_now_ms();
    else if (el >= AGAIN_MS || (!runs_locked(deck) && (el >= LOCK_MS || !locked()))) go_on(l, deck, 1);
}
static void autoplay_poll(void)
{
    if (!g_on) return;
    xrr_autoplay_go();
    pthread_mutex_lock(&g_mx);
    for (int d = 0; d < 2; d++) {
        struct ap_list *l = &g_l[d];
        if (!l->asked) continue;
        long el = xrr_now_ms() - l->ms;
        struct rrp_transport t; uint32_t seen;
        int w = where(l, d);
        if (w == 2) {
            arrived(l, d);
            if (!no_file(d)) l->bad = 0;
            else if (l->bad < 3 && xrr_autoplay_get() == 1) { l->bad++; xrr_log("AUTOPLAY deck %d: the player has no file for that song, the next one", d + 1); go_on(l, d, 1); }
        } else if (w == 1 && !l->tries && el < GIVE_UP_MS) look_again(l, d, el);
        else if (w == 1 && el >= AGAIN_MS && l->tries == 1 && l->stood >= 0 && l->kind[l->asked - 1] && xrr_autoplay_get() == 1 &&
                 !rrp_deck_transport(d, &t, &seen) && !t.playing && t.elapsed_ms == l->stood) {
            go_on(l, d, 1);
        } else if (el >= GIVE_UP_MS || (w == 1 && el >= AGAIN_MS) || !l->kind[l->asked - 1]) {
            xrr_log("AUTOPLAY deck %d: song %d was not loaded, the deck stays as it is", d + 1, l->asked);
            l->asked = 0;
        }
    }
    pthread_mutex_unlock(&g_mx);
}

static int g_no;                                                  /* refused: Automix asks again and again, the log has it once */
int xrr_autoplay_use(void)
{
    static const uint32_t C[][2] = { AP_NEXT_CODE };
    static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&mx);
    if (!g_hook && !g_no) {
        g_hook = 1;                                               /* before the patch: the first question may come at once */
        if (!xrr_autoplay_words(C, (int)(sizeof C / sizeof *C), "the next song") || xrr_call_hook_plain(AP_NEXT_SITE, A_DB_NEXT, (void *)next_song) != 0) { g_hook = 0; g_no = 1; }
    }
    pthread_mutex_unlock(&mx);
    return g_hook ? 0 : -1;
}
/* 1 = another song comes after the one on this deck; from the player's own list: it has a track number there */
static int more(int deck)
{
    uint8_t r[RRP_REC_BYTES]; struct { unsigned state, load, mid, id; } v; const struct ap_list *l = &g_l[deck]; int has;
    if (rrp_deck_rec_raw(deck, r)) return 0;
    memcpy(&v, r, sizeof v);
    if (v.state != RRP_DECK_LOADED) return 0;
    if (!rrp_rec_byid(r)) return 1;
    if (!g_on || !where(l, deck)) return 0;
    return next_free(l, deck, &has) >= 0;
}
int xrr_autoplay_follows(void)
{
    static int last; struct rrp_transport t; uint32_t seen; int on[2], yes = 0;
    if (xrr_autoplay_get() != 1) return 0;
    if (xrr_automix_brings && xrr_automix_brings()) return xrr_automix_brings() == 1;      /* 2: the hand starts it */
    if (pthread_mutex_trylock(&g_mx)) return last;                /* a song is being asked for right now */
    for (int d = 0; d < 2; d++) on[d] = !rrp_deck_transport(d, &t, &seen) && t.playing;
    for (int d = 0; d < 2; d++) if (on[d] || (!on[0] && !on[1])) yes |= more(d);
    pthread_mutex_unlock(&g_mx);
    return last = yes;
}

static int autoplay_init(void)
{
    g_on = 1; g_no = 0;
    if (xrr_autoplay_use()) { g_on = 0; return -1; }
    if (xrr_track_keys) xrr_track_keys();
    int s = xrr_autoplay_get();
    xrr_log("AUTOPLAY_READY our list goes on when the player's AUTO PLAY MODE is on (now %s)", s < 0 ? "not known" : s ? "ON" : "OFF");
    return 0;
}

const xrr_module xrr_mod_autoplay = { "autoplay", 1, autoplay_init, autoplay_poll, 0 };
