/* load_hand.h -- ExtendRR platform: a LOAD by hand always wins. Part of decks.c, which includes it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A deck that is loading takes no other song (state 7 in its record). A press that comes then is not lost: it is kept, the newest one of
 * each deck, and carried out as soon as the deck has finished. As long as one is kept or on its way, nobody else loads there: Automix,
 * Radio and AUTO PLAY get "not now" (rrp_load_id: -5). Seen on the player (26 Dec 2026): Automix had asked for a song of its own, LOAD
 * came 0.4 s later and was refused.
 * It is asked for with the player's own function, so a deck that plays takes it only if the player lets it. It ends by itself, and
 * rrp_load_result says why: another song came from elsewhere, its stick is out, the deck plays and LOAD LOCK is on, KEPT_MS are over; or BACK.
 * press, go and drop: the menu thread. The rest: any thread but the audio thread. The player is never called with the lock held.
 */
#define KEPT_MS  8000                    /* the longest load on the player took 4.1 s */
#define NEW_MS   400                     /* an accepted load shows in the record within 0.31 s. Before that the deck counts as loading, too */
#define SHOW_MS  1000                    /* it does not show by then: it was not taken (rrp_load_tick) */
#define STAND_MS 1500                    /* LOAD LOCK is on and the deck plays: so long for whoever is about to stop it (AUTO CUE off, Automix stops it) */
#define ASKS     3

static pthread_mutex_t g_hand_mx = PTHREAD_MUTEX_INITIALIZER;
static struct kept {                             /* kind 0 = none */
    int kind; uint32_t id; char title[64]; long at, asked, stood;          /* since when; when the player was asked for it, 0 = not yet; since when the deck could take it */
    int was_kind, to_kind, asks; uint32_t was_id, to_id;                   /* what the deck had at the press, and what was on its way to it (0 = not known) */
} g_kept[2];
static int g_over[2]; static uint32_t g_over_id[2];                         /* what came of the last one, for rrp_load_result */
static int g_asking[2];                          /* somebody is calling the player for that deck right now */

static int locks_out(int d)                      /* the player would take no song there */
{
    return xrr_load_locked && xrr_load_locked() == 1 && rrp_deck_may_play(d);
}
static int loads_now(int d, uint32_t *state, int *kind, uint32_t *id)      /* it loads, or was asked so shortly ago that it does not show it yet */
{
    long at = g_watch[d].at, el = xrr_now_ms() - at;
    if (rrp_deck_rec(d, state, kind, id)) { *state = 0; return 1; }
    return *state == RRP_DECK_LOADING || g_asking[d] || (at && (el < NEW_MS || (el < SHOW_MS && !(*kind == g_watch[d].kind && *id == g_watch[d].id))));
}
static int by_hand(int d)
{
    uint32_t st, id; int kind;
    return g_kept[d].kind || (g_watch[d].hand && g_watch[d].at && loads_now(d, &st, &kind, &id));
}
int rrp_load_by_hand(int deck)
{
    if ((unsigned)deck > 1) return 0;
    pthread_mutex_lock(&g_hand_mx); int r = by_hand(deck); pthread_mutex_unlock(&g_hand_mx);
    return r;
}
static void ends(int d, int why, const char *what)
{
    xrr_log("BRW_LOAD deck=%d the kept press for id %u is over after %ld ms: %s", d + 1, g_kept[d].id, xrr_now_ms() - g_kept[d].at, what);
    if (why == RRP_LOAD_OTHER) g_watch[d].at = 0;                    /* nor does the one before it come any more */
    g_over_id[d] = g_kept[d].id; __atomic_store_n(&g_over[d], why, __ATOMIC_RELEASE); g_kept[d].kind = 0;
}
static int ask_as(int d, int kind, uint32_t id, const char *title, int hand)      /* g_asking[d] is set: nobody else asks meanwhile */
{
    int rc = load_known() ? ask_player(d, kind, id, title, hand) : -3;
    pthread_mutex_lock(&g_hand_mx); g_asking[d] = 0; pthread_mutex_unlock(&g_hand_mx);
    return rc;
}
int rrp_load_hand(int deck, int kind, uint32_t id, const char *title)
{
    uint32_t st = 0, on = 0; int on_kind = 0, busy, same = 0;
    if ((unsigned)deck > 1 || (kind != 2 && kind != 3)) return -2;
    if (!load_known()) return -3;
    pthread_mutex_lock(&g_hand_mx);
    struct kept *k = &g_kept[deck];
    busy = loads_now(deck, &st, &on_kind, &on);
    if (busy && !st) { pthread_mutex_unlock(&g_hand_mx); return -4; }        /* the record cannot be read: as rrp_load_id */
    if (!busy) { k->kind = 0; g_asking[deck] = 1; }
    else {
        int to_kind = st == RRP_DECK_LOADING ? on_kind : g_asking[deck] ? 0 : g_watch[deck].kind; uint32_t to = st == RRP_DECK_LOADING ? on : to_kind ? g_watch[deck].id : 0;
        if ((same = to_kind == kind && to == id)) { k->kind = 0; if (!g_watch[deck].at) asked(deck, kind, id, 1); else { g_watch[deck].kind = kind; g_watch[deck].id = id; g_watch[deck].hand = 1; } }        /* that one is on its way already: pressed twice, or Automix had the same idea */
        else {
            *k = (struct kept){ .kind = kind, .id = id, .at = xrr_now_ms(), .was_kind = on_kind, .was_id = on, .to_kind = to_kind, .to_id = to };
            snprintf(k->title, sizeof k->title, "%s", title ? title : "");
        }
    }
    pthread_mutex_unlock(&g_hand_mx);
    if (!busy) return ask_as(deck, kind, id, title, 1);
    if (same) { xrr_log("BRW_LOAD deck=%d id %u by hand: it is on its way there already", deck + 1, id); return 1; }
    xrr_log("BRW_LOAD deck=%d id %u by hand: the deck is loading (state %u), kept until it can take it", deck + 1, id, st);
    return 2;
}
int rrp_load_drop(void)                          /* BACK. The deck whose press was taken back + 1, 0 = none was waiting */
{
    int was = 0;
    pthread_mutex_lock(&g_hand_mx);
    for (int d = 0; d < 2; d++) if (g_kept[d].kind && !g_kept[d].asked) { ends(d, 0, "taken back"); was = d + 1; }
    pthread_mutex_unlock(&g_hand_mx);
    return was;
}
int rrp_load_waits(void) { return __atomic_load_n(&g_kept[0].kind, __ATOMIC_RELAXED) || __atomic_load_n(&g_kept[1].kind, __ATOMIC_RELAXED); }
static int may_go(int d)                         /* with the lock. 1 = now */
{
    struct kept *k = &g_kept[d]; long now = xrr_now_ms(); uint32_t st = 0, id = 0; int kind = 0, busy = loads_now(d, &st, &kind, &id);
    if (kind == k->kind && id == k->id && (st == RRP_DECK_LOADING || (!busy && st == RRP_DECK_LOADED))) { k->kind = 0; return 0; }       /* it is on its way, or there: rrp_load_tick tells the rest */
    if (now - k->at > KEPT_MS && !(k->asked && now - k->asked < SHOW_MS)) { ends(d, RRP_LOAD_LATE, "it took too long"); return 0; }
    if (st == RRP_DECK_LOADING && !k->to_kind) { k->to_kind = kind; k->to_id = id; }
    int theirs = (kind == k->to_kind && id == k->to_id) || (st != RRP_DECK_LOADING && kind == k->was_kind && id == k->was_id);
    if (!theirs && id && (st == RRP_DECK_LOADING || !busy)) { ends(d, RRP_LOAD_OTHER, "another song came on that deck"); return 0; }
    if (busy) { k->stood = 0; return 0; }
    if (rrp_media_state && !rrp_media_state(k->kind)) { ends(d, RRP_LOAD_OUT, "its stick is out"); return 0; }
    if (!k->stood) k->stood = now | 1;
    if (locks_out(d)) { if (now - k->stood > STAND_MS) ends(d, RRP_LOAD_NOT, "the deck plays, and LOAD LOCK is on"); return 0; }
    if (k->asks >= ASKS) { ends(d, RRP_LOAD_NOT, "the deck does not take it"); return 0; }
    k->asks++; k->asked = now | 1; g_asking[d] = 1;
    return 1;
}
void rrp_load_go(void)
{
    for (int d = 0; d < 2 && rrp_load_waits(); d++) {
        struct kept k = { 0 };
        pthread_mutex_lock(&g_hand_mx);
        int go = g_kept[d].kind && may_go(d);
        if (go) k = g_kept[d];
        pthread_mutex_unlock(&g_hand_mx);
        if (!go) continue;
        int rc = ask_as(d, k.kind, k.id, k.title, 1);
        if (rc == 1 && k.asks == 1) { g_over_id[d] = k.id; __atomic_store_n(&g_over[d], RRP_LOAD_ASKED, __ATOMIC_RELEASE); }
        if (rc != 1) { pthread_mutex_lock(&g_hand_mx); ends(d, RRP_LOAD_NOT, "the player refused"); pthread_mutex_unlock(&g_hand_mx); }
    }
}
