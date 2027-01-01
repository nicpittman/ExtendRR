/* browser_press.c -- ExtendRR: the song list, what a press does: PUSH, BACK, LOAD, TAG TRACK and UP NEXT. Menu thread only; the keys
 * themselves come from menu/menu_keys.c.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "browser_in.h"
#include "chips.h"
#include "home.h"
#include "../autoplay/autoplay.h"
#include "../../ask/warn.h"
#include "../galaxy/galaxy.h"
#include "../../ask/listen.h"
#include "../deckc/deckc.h"
#include "../keep/keep.h"
#include "../radio/radio.h"
#include "../../ask/menu.h"
#include "../../ask/playerset.h"
#include "browser_own.h"

XRR_MAY_LACK(xrr_warn_say);
XRR_MAY_LACK(xrr_screen_keys);       /* ask/menu.h; the same */
XRR_MAY_LACK(xrr_listen_start);
XRR_MAY_LACK(xrr_deckc_list_load);
XRR_MAY_LACK(xrr_radio_from);       /* ../radio/radio.h; not in every host test */
XRR_MAY_LACK(xrr_load_locked);       /* ask/menu.h */
XRR_MAY_LACK(xrr_keep_sounds);       /* ../keep/keep.h; the same */

static int gone(void)
{
    if (!BOTH || !ON_SONG || !brl_plays[V.cur].gone) return 0;
    if (KEPT) brl_say(M_WAIT, "STICK IS OUT: IT PLAYS ONLY ON ITS DECK", 0); else brl_say(M_WAIT, TAGS || MY ? "THE STICK WITH THIS SONG IS OUT" : brl_plays[V.cur].gone == 1 ? "THE STICK WITH THIS SONG IS OUT" : "NOT IN THE STICK'S LIBRARY", 0);
    return 1;
}

/* PUSH on a song: the deck that is free: the one that does not play, or an empty one. -1 = both could be meant, or neither: the box asks. FREE_NONE: both play */
#define FREE_NONE (-2)
static int free_deck(void)
{
    int plays[2], empty[2];
    for (int d = 0; d < 2; d++) {
        struct rrp_transport t = { 0, 0, 0 }; uint32_t seen, st = 0, id; int kind;
        if (rrp_deck_rec(d, &st, &kind, &id)) return -1;
        /* its stick is out and it goes on from memory: the record says empty, the deck is not */
        empty[d] = rrp_deck_bare(st) && (!xrr_keep_sounds || xrr_keep_sounds(d, &kind, &id) == -1);
        if (!empty[d] && st != RRP_DECK_LOADING && rrp_deck_transport(d, &t, &seen)) return -1;
        plays[d] = t.playing;
    }
    if (plays[0] != plays[1]) return plays[0];
    return plays[0] ? FREE_NONE : empty[0] ? 0 : empty[1] ? 1 : -1;
}
/* SHIFT + PUSH, SHIFT + LOAD: before the push or the load itself. xrr_brw_close: 1, once = the deck has taken the song, close the list. With
 * LOAD LOCK it does not take it: then the list stays and says so */
void xrr_brw_go(void) { brl_goes = 1; }
int xrr_brw_close(void)
{
    uint32_t st, id; int kind;
    if (!brl_closes || rrp_deck_rec(brl_closes - 1, &st, &kind, &id) || id != brl_close_id) return 0;
    brl_closes = 0;
    return 1;
}

/* the LIST MENU's "Move this song", in UP NEXT, TAG LIST and MY PLAYLISTS: picks the song under the cursor up */
void brw_move_go(void)
{
    if (!(UP || TAGS || MY) || !ON_SONG || brl_moving) return;
    if (brl_nit < 2) { brl_say(M_HINT, "THERE IS ONLY ONE SONG", 0); return; }
    brl_moving = brl_plays[V.cur].nr; brl_hand.cat = V.cat; brl_hand.ctx = V.ctx; brl_hand.from = V.cur;
    brl_say(M_WAIT, "TURN TO MOVE, PUSH TO SET", 0);
}
/* PUSH then: sets it down where it is shown now */
static void set_down(void)
{
    if (UP && !brw_up_move(brl_moving, brl_up_below())) return;  /* one of the two is gone just now: the next tick shows it, then PUSH again */
    brl_moving = 0; brl_msg[0] = 0; brl_say_nr++;
    brl_up_news(1);
}

/* Both decks play and nobody has used Deck 3 or 4 since power-on: PUSH PUSH must not take PLAY 1 and FADER 1 away from the deck in the mix. So the box
 * begins on PREVIEW. With 2 decks it does not: there LOAD LOCK is the player's own answer */
static int box_hears(int free) { return free == FREE_NONE && brl_load_decks() > 2 && !(xrr_deckc_used && xrr_deckc_used()) && brl_load_hear(); }
static int box_first(void)                       /* else it begins there: the deck of the player that is free, else an extra deck that is, else the one whose song is the older one */
{
    const int d = free_deck(), was = d < 0 ? brw_mix_newest(3) : 0; struct xdeck x;
    if (d >= 0) return d;
    for (int k = 2; k < brl_load_decks(); k++) if (!(xdeck_now(k, &x) && x.playing)) return k;
    return was == 0;
}
static void box_open(int go) { brl_load = box_hears(free_deck()) ? BRW_LOAD_HEAR : box_first() + 1; brl_goes = go; brl_dirty = 1; }
static void push_song(void)
{
    const int go = brl_goes, d = brl_moving && !go ? -1 : free_deck();
    brl_goes = 0;
    if (brw_sky() && !go && brw_sky_closer()) { brl_dirty = 1; return; }
    if (brw_sky() && (!go || d < 0)) { box_open(go); return; }       /* there PUSH always asks */
    if (brl_moving && !go) set_down();
    else if (!brl_pro && MIXES && !go && brl_mix_other()) return;
    else if (brl_pro && !go && brl_load_decks() > 2) {     /* with 3 or 4 decks more than one may be meant: it asks, the free one is chosen already */
        if (!gone()) box_open(0);
    }
    else if (d >= 0) { brl_goes = go; xrr_brw_load(d); }
    else if (!brl_pro) brl_say(M_HINT, "LOAD 1 OR 2 TO LOAD", 0);
    else if (!gone()) { brl_load = 1; brl_goes = go; brl_dirty = 1; }        /* the player's TRACK MENU: PUSH, PUSH = deck 1 */
}
void xrr_brw_push(void)
{
    if (!brl_waits) brl_stick_wait = 0;
    if (brw_more_push() || brw_find_push() || (!brl_load && brw_chips_push())) { brl_goes = 0; return; }
    if (V.cur >= (int)brl_nit) { brl_goes = 0; if (MIXES) brl_mix_other(); return; }      /* nothing fits this deck's track: the other's may */
    const struct item *it = &brl_it[V.cur];
    const char *nm = brl_sp + it->name;
    if (brl_load && brl_load == brl_load_other()) { brl_load = brl_goes = 0; brl_mix_other(); return; }
    if (brl_load == BRW_LOAD_HEAR) { brl_load = brl_goes = 0; brl_dirty = 1; if (!brl_load_hear() || !xrr_listen_start()) brl_say(M_WAIT, "NO PREVIEW NOW", 0); return; }
    if (brl_load == 4 && brl_load_off()) { brl_load = brl_goes = 0; brl_dirty = 1; xrr_brw_note(0, xrr_deckc_four_why()); return; }
    if (brl_load > 2) {                            /* 3 = the left side's, 4 = the right side's. Gone meanwhile: nothing */
        const int side = brl_load - 3;
        brl_load = brl_goes = 0; brl_dirty = 1;
        if (side < brl_load_decks() - 2) xrr_deckc_list_load(side);
        return;
    }
    if (brl_load) { xrr_brw_load(brl_load - 1); return; }
    if (it->type == I_TRACK) { push_song(); return; }
    brl_goes = 0;
    if (brl_pro && brl_msg_k == M_HINT) brl_msg_off();   /* here and at BACK: another list, another hint */
    switch (it->type) {
    case I_SRC: V.src = (int)it->key; V.lvl = L_CAT; break;
    case I_STOCK: if (brl_stick_state((int)it->key) == RRP_STICK_LIBRARY) brw_first((int)it->key); else brw_stock_go(); return;
    case I_HOME: case I_FAV: brw_home_push(it); return;
    case I_WORD: brw_find_word_push((int)it->key); return;
    case I_WIDE: brw_find_wide(); return;
    case I_UP: V.cat = it->key ? C_TAG : C_UP; V.nfold = 0; V.ctx = 0; V.lvl = L_TRK; break;
    case I_CAT:
        V.cat = (int)it->key; V.nfold = 0; V.ctx = V.cat == C_HIST ? HIST_NOW : 0;
        if (V.cat == C_FIND) { brw_find_enter(); return; }
        V.lvl = V.cat == C_PLAYLIST || V.cat == C_ARTIST || PLACE || (V.cat == C_HIST && brl_hist_on_stick()) ? L_LIST : L_TRK;
        if (HIST) snprintf(V.ctxname, sizeof V.ctxname, "THIS SESSION");
        if (MIXES) { brw_mix_open(V.src, 0); brl_sort.step[1] = 0; }
        break;
    case I_FOLDER:
        if (V.nfold >= MAXFOLD) { brl_say(M_WAIT, "FOLDERS TOO DEEP", 0); return; }
        snprintf(V.crumb[V.nfold], sizeof V.crumb[0], "%s", nm);
        V.fold[V.nfold++] = it->key;
        break;
    case I_PLAYLIST: case I_ARTIST: case I_HIST: case I_GROUP:
        V.ctx = it->key; snprintf(V.ctxname, sizeof V.ctxname, "%s", nm); V.lvl = L_TRK;
        break;
    }
    V.top = 0;
    brl_rebuild(0, 0);
    brl_scroll();
}

int xrr_brw_back(void)
{
    uint32_t want = 0;
    if (brw_more_back()) return 0;
    const int waits = brl_waits;
    brl_stick_wait = 0;
    if (waits) { brl_rebuild(1, (uint32_t)waits); brl_scroll(); return 0; }      /* not waiting any more: the start page */
    if (brl_load) { brl_load = brl_goes = 0; brl_dirty = 1; return 0; }
    if (brl_pro && brl_msg_k == M_HINT) brl_msg_off();
    const int kept = rrp_load_drop();
    if (kept) { brl_keeps &= ~(1 << (kept - 1)); brl_closes = 0; brl_say(M_WAIT, "LOAD %d CANCELLED", kept); return 0; }
    if (brw_chips_back()) return 0;
    if (V.lvl == L_TRK && (brl_only_on() || V.chips)) { brl_only_off(); return 0; }
    if (brw_find_back()) return 0;
    if (brw_sky() && (xrr_gal_near(-1) || brw_sky_wider())) { brl_dirty = 1; return 0; }
    if (V.lvl == L_TRK && V.cat == C_STEMS && brl_stemgo) { brl_stemgo = 0; if (brl_at_trip()) brw_trip_back(); return 1; }
    if (brl_at_trip()) { brw_trip_back(); return 0; }
    if (SKY) { V.lvl = L_SRC; V.top = 0; brl_rebuild(1, HOME_GAL); brl_scroll(); return 0; }
    if (brl_moving) {                                /* it stays where it was */
        want = brl_moving; brl_moving = 0; brl_msg[0] = 0; brl_say_nr++;
        if (!UP) { if (V.cur != brl_hand.from) xrr_brw_sort(brl_hand.from - V.cur); brl_dirty = 1; return 0; }
        brw_up_news(1); brl_rebuild(1, want); brl_scroll();
        return 0;
    }
    switch (V.lvl) {
    case L_SRC: return 1;
    case L_CAT: V.lvl = L_SRC; want = (uint32_t)V.src; break;
    case L_LIST:
        if (V.cat == C_MY) { want = HOME_MY; V.lvl = L_SRC; break; }
        if (V.cat == C_PLAYLIST && V.nfold) { want = V.fold[--V.nfold]; break; }
        V.lvl = L_CAT; want = (uint32_t)V.cat; break;
    case L_TRK:
        if ((UP || TAGS) && brl_was.by) { int by = brl_was.by; brl_was_back(); return by == 2; }
        if (UP || TAGS) { want = TAGS; V.lvl = L_SRC; break; }
        if (KEPT) { want = HOME_KEPT; V.lvl = L_SRC; break; }
        if (V.cat != C_PLAYLIST && V.cat != C_ARTIST && V.cat != C_MY && !PLACE && !(V.cat == C_HIST && brl_hist_on_stick())) { V.lvl = L_CAT; want = (uint32_t)V.cat; }
        else { V.lvl = L_LIST; want = V.ctx; }
        break;
    }
    V.top = 0;
    brl_rebuild(1, want);
    V.top = V.cur - ROWS / 2;            /* the item we came from, in the middle */
    brl_scroll();
    return 0;
}

/* its key: UP NEXT, and once more back to where it was pressed. opened: the browser was opened for it. 1 = close it */
static int own_key(int cat, int opened)          /* C_UP or C_TAG */
{
    const int there = V.lvl == L_TRK && V.cat == cat;
    brl_load = 0;
    brw_more_off();                              /* a menu or a jump was about the list that goes */
    if (there && !opened) { if (brl_moving) xrr_brw_back(); return xrr_brw_back(); }
    if (there) brl_was.by = 0;
    else if (!(UP || TAGS) || !brl_was.by) { brl_was.key = brl_cur_key(&brl_was.ok); brl_was.v = V; brl_was.by = opened ? 2 : 1; }      /* from one of the two to the other: BACK leads to where the first was opened */
    V.cat = cat; V.lvl = L_TRK; V.nfold = 0; V.ctx = 0; V.top = 0; V.chips = 0;
    brl_rebuild(0, 0); brl_scroll();
    return 0;
}

int xrr_brw_upnext(int opened)
{
    const int tags = brw_tag_on();
    if (tags) brw_tag_list_key();                /* held: on to UP NEXT */
    return own_key(tags ? C_TAG : C_UP, opened);
}
void brw_own_go(int cat) { if (!(V.lvl == L_TRK && V.cat == cat)) own_key(cat, 0); }

/* AUTO PLAY MODE, TRACK > and TRACK <: the loaded song and those shown above and below it, in this order */
static void hand_over(int deck)
{
    int first = V.cur > AP_PREV ? V.cur - AP_PREV : 0, n = 0;
    for (int i = first; i < (int)brl_nit; i++) {
        if (brl_it[i].type != I_TRACK) continue;
        if ((HIST || TAGS || MY) && brl_plays[i].gone && i != V.cur) continue;
        int kind = BOTH ? brl_plays[i].src : V.src;
        if (!n++) xrr_autoplay_from(deck, kind, brl_it[i].key);
        else if (!xrr_autoplay_then(deck, kind, brl_it[i].key)) break;
        if (i == V.cur) xrr_autoplay_here(deck);
    }
}
/* RR Radio's THIS LIST: the list as it stands on the screen, sorted and filtered, from the loaded song on and once around */
static void radio_list(int deck)
{
    uint32_t n = 0;
    if (SKY) {                                   /* the songs of the map, those that follow best first, as BEAT < and > go through them */
        char name[48]; uint32_t *of = xrr_radio_from && xrr_gal_list ? xrr_gal_list(&n, name, sizeof name) : NULL;
        if (of) xrr_radio_from(deck, V.src, of, n, name);
        return;
    }
    uint32_t *id = xrr_radio_from && !BOTH ? malloc(brl_nit * sizeof *id) : NULL;
    if (!id) return;
    for (uint32_t i = 0; i < brl_nit; i++) { const struct item *it = &brl_it[((uint32_t)V.cur + i) % brl_nit]; if (it->type == I_TRACK) id[n++] = it->key; }
    xrr_radio_from(deck, V.src, id, n, brl_order.only[0] ? brl_order.only : V.cat == C_TRACK ? "TRACK" : MIXES ? "BEST MATCHES" : V.ctxname);
}
/* The player's LOAD LOCK is on and this deck plays: it takes no song. Said before the player is asked, which would only put its own box up. 1 = so it is */
static int plays_locked(int d)
{
    return xrr_load_locked && xrr_load_locked() == 1 && rrp_deck_may_play(d);
}
static void locked(int d)
{
    if (plays_locked(d)) brl_say(M_WAIT, "LOAD LOCK IS ON: STOP DECK %d FIRST", d + 1);
    else brl_say(M_WAIT, "DECK %d DID NOT LOAD THE SONG. TRY AGAIN", d + 1);
}
void brl_load_says(int d, int r)
{
    if (r != RRP_LOAD_ASKED) brl_keeps &= ~(1 << d);
    if (r == RRP_LOAD_THERE) { brl_say(M_DONE, "LOADED ON DECK %d", d + 1); return; }
    if (r == RRP_LOAD_ASKED) { brl_say(M_DONE, "LOADING YOUR SONG ON DECK %d", d + 1); return; }
    brl_closes = 0;
    if (r == RRP_LOAD_NO_FILE) brl_say(M_FAIL, "DECK %d: FILE NOT FOUND. INSERT THE STICK AGAIN", d + 1);
    else if (r == RRP_LOAD_OTHER) brl_say(M_WAIT, "DECK %d HAS ANOTHER SONG. LOAD AGAIN", d + 1);
    else if (r == RRP_LOAD_LATE) brl_say(M_WAIT, "DECK %d TOOK TOO LONG. LOAD AGAIN", d + 1);
    else if (r == RRP_LOAD_OUT) brl_say(M_WAIT, "THE STICK WITH THIS SONG IS OUT", 0);
    else locked(d);
}
void xrr_brw_kept(int open)
{
    static const char *const WHY[] = { [RRP_LOAD_NOT] = "The deck is playing. Stop it, then load again.", [RRP_LOAD_NO_FILE] = "File not found. Remove the stick and insert it again.",
        [RRP_LOAD_OTHER] = "Another song was loaded. Load your song again.", [RRP_LOAD_LATE] = "The deck took too long. Load the song again.", [RRP_LOAD_OUT] = "The stick with this song is out." };
    rrp_load_go();
    if (open) return;                            /* xrr_brw_tick says it */
    for (int d = 0; d < 2; d++) {
        uint32_t id; int r = brl_keeps >> d & 1 ? rrp_load_result(d, &id) : 0;
        if (r && r != RRP_LOAD_ASKED) brl_keeps &= ~(1 << d);
        if (r > 0 && r < (int)(sizeof WHY / sizeof *WHY) && WHY[r] && xrr_warn_say) xrr_warn_say(&(struct xrr_warn){ d ? "load2" : "load1", XRR_WARN_ATTENTION, d + 1, "YOUR SONG DID NOT LOAD", WHY[r], 4000 });
    }
}
void xrr_brw_load(int deck)
{
    const int go = brl_goes;
    brl_goes = 0;
    if (deck < 0 || deck > 1) return;
    brw_more_off(); brl_dirty = 1;
    if (brw_find_load()) { brl_load = 0; return; }
    brl_load = 0;
    if (!ON_SONG) { brl_say(M_WAIT, "CHOOSE A SONG, THEN LOAD %d", deck + 1); return; }
    const struct item *it = &brl_it[V.cur];
    if (gone()) return;
    if (plays_locked(deck)) { locked(deck); return; }
    int rc = rrp_load_hand(deck, BOTH ? brl_plays[V.cur].src : V.src, it->key, brl_sp + it->name);
    if (rc == 1 || rc == 2) { brl_say(M_DONE, rc == 2 ? KEPT_SAYS : "LOADING ON DECK %d", deck + 1); if (rc == 2) brl_keeps |= 1 << deck; else brl_keeps &= ~(1 << deck); hand_over(deck); radio_list(deck); brw_find_used(); brl_closes = go ? deck + 1 : 0; brl_close_id = it->key; }
    else if (rc == 0) brl_say(M_FAIL, "DECK %d DID NOT LOAD THE SONG", deck + 1);
    else if (rc == -4) brl_say(M_WAIT, "DECK %d IS STILL LOADING", deck + 1);
    else brl_say(M_FAIL, "LOAD NOT AVAILABLE (%d)", rc);
    brl_mark_ms = 0;
}

/* SHIFT + LOAD: the song under the cursor for deck C (../deckc/deckc.c, which knows what comes of it). 1 = it is a song. Menu thread */
int xrr_brw_pick(int *kind, uint32_t *id)
{
    brl_load = 0; brl_dirty = 1;
    if (!ON_SONG || gone()) return 0;
    *kind = BOTH ? brl_plays[V.cur].src : V.src; *id = brl_it[V.cur].key;
    return 1;
}
void xrr_brw_note(int good, const char *text) { brl_say_name(good ? M_DONE : M_WAIT, "%s", text); }

/* TAG TRACK, with SHIFT or without: our TAG LIST, held UP NEXT (taglist_page.c); with tag_list = stock UP NEXT. The player's tags are on the stick, and nothing of ours writes there */
void xrr_brw_tag(int shift)
{
    brl_load = 0; brl_dirty = 1;
    if (shift && xrr_screen_keys && xrr_screen_keys()) { brl_say(M_WAIT, "STOCK TAGS: IN THE STOCK LIST", 0); return; }      /* the player would tag what its own list has, unseen */
    if (!brw_tag_key()) brw_queue_song();
}
void brw_queue_song(void)
{
    int r;
    brl_load = 0; brl_dirty = 1;
    brw_more_off();
    if (brw_find_types()) { brw_find_rest(); brl_say(M_WAIT, "CHOOSE A SONG FIRST", 0); return; }
    if (V.lvl == L_LIST && V.cur < (int)brl_nit && (brl_it[V.cur].type == I_PLAYLIST || brl_it[V.cur].type == I_ARTIST || brl_it[V.cur].type == I_GROUP)) {      /* all of it, as on the player */
        const struct brw_place was = V; const uint32_t key = brl_it[V.cur].key;
        xrr_brw_push(); brw_queue_list(); V = was; brl_rebuild(1, key); brl_scroll();
        return;
    }
    if (!ON_SONG) { brl_say(M_WAIT, "CHOOSE A SONG FIRST", 0); return; }
    if (UP) r = xrr_upnext_take(brl_plays[V.cur].nr) ? UP_REMOVED : UP_NONE;
    else if (gone()) return;
    else r = brw_up_tag(BOTH ? brl_plays[V.cur].src : V.src, brl_it[V.cur].key);
    brl_up_news(0);                                  /* first: it takes down the word on moving a song */
    if (r == UP_ADDED) brl_say(M_DONE, "ADDED TO UP NEXT", 0);
    else if (r == UP_REMOVED) brl_say(M_HINT, "REMOVED FROM UP NEXT", 0);
    else if (r == UP_FULL) brl_say(M_WAIT, "UP NEXT IS FULL", 0);
}
