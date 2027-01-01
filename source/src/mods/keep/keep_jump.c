/* keep_jump.c -- ExtendRR: TRACK SEARCH back to the beginning of a song that is in memory is a jump, not a load.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stock player stops the sound and loads the same song once more: 1.5 to 3.9 s on the player (test15). When its beginning is in memory
 * the deck can go there at once, and ends as it would after that load (rr108.h, KEEP_JUMP_CODE): with AUTO CUE off at 0:00, playing if it played;
 * with AUTO CUE on at the cue that AUTO CUE has set, in standby.
 *
 * Only what is certain. The player's own way for everything else: the beginning is not here, a cue the DJ has set himself with AUTO CUE on, a
 * search or a load that runs, slip or reverse at work, an engine that is busy, less than 2 s after the beginning. A second press soon after
 * ours means the song before this one, as on the stock player: there the time of the last press says so, and that is what we write.
 *
 * And a deck that plays from memory while its stick is out: TRACK SEARCH would stop it first and then find no song. So there the keys that
 * do not lead to the beginning do nothing, and the deck says why.
 *
 * All of it is on the key thread, as the pads' own jumps are. Setting: rescue_jump, and only while the mods are on.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../autoplay/autoplay.h"
#include "../../ask/warn.h"
#include "keep.h"
#include "keep_beat.h"
#include "keep_core.h"
#include "../../ask/busy.h"
#define GET(x)    __atomic_load_n(&(x), __ATOMIC_SEQ_CST)
#define SET(x, v) __atomic_store_n(&(x), (v), __ATOMIC_SEQ_CST)
#pragma weak xrr_slip_deck
int xrr_slip_deck(int d, int *slip, int *rev);               /* ../slip/slip.h */
XRR_MAY_LACK(xrr_automix_deck);        /* ../automix/automix.h */

#define NEAR_MS  2000                            /* as START_MS of ../autoplay: so near to the beginning the key means the song before */
#define BEGIN    16u                             /* pieces of 64 KB that have to be there */

static int g_want, g_known;                      /* g_known: 1 = the player's code is the known one, -1 = it is not */
static long g_jumped[2];                         /* when, 0 = not lately */

static int flag(uint32_t at) { uint8_t b = 1; return rrp_peek(at, &b, 1) || b; }                                       /* cannot be read: as if it were set */
static int flag_behind(uint32_t at, uint32_t off, int none) { uint32_t p; return rrp_peek_word(at, &p) ? 1 : !p ? none : flag(p + off); }
static uint32_t player_of(int d)
{
    uint32_t pe, list, p; return !rrp_peek_word(PE_CELL, &pe) && pe && !rrp_peek_word(pe + PE_PLAYERS, &list) && list && !rrp_peek_word(list + sizeof(uint32_t) * (unsigned)d, &p) ? p : 0;
}
static int busy(int d, uint32_t p)               /* the engine is at something: the looks of its own beat jump (../jump) */
{
    int slip = 0, rev = 0, slips = 0; int32_t ms;
    if (xrr_slip_deck && !xrr_slip_deck(d, &slip, &rev) && rev == 1) return 1;
    return rrp_deck_slip(d, &slips, &ms) || slips || !flag(p + SS_PL_LOADED) || flag(p + SS_PL_LOADING) || flag(p + PL_F36) || flag(p + PL_E67) || flag(p + PL_F27) || flag_behind(p + PL_F04, 12, 0) || flag_behind(p + PL_E9C, 8, 1);
}
static int here(struct kp_song *k, uint32_t from)        /* the song from that byte on, enough of it for the deck to go on */
{
    uint32_t to = from + BEGIN * KP_PIECE, size = GET(k->size);
    return !GET(k->check) && (GET(k->state) == KP_WHOLE || kp_here(k, from, to < size ? to : size));
}
static int jump(int d, uint32_t p, struct kp_song *k, int alone, int at)
{
    uint32_t dj, ac, r, search; int32_t in, out; int cue = 0;
    if (rrp_peek_word(DJIF_CELL, &dj) || !dj || rrp_peek_word(TS_WORK + TS_WORK_SIZE * (unsigned)d, &search) || search || busy(d, p)) return 0;
    if (rrp_peek_word(p + SS_PL_AUTOCUE, &ac) || !ac) return 0;
    if (flag(ac + SS_AC_ON)) {
        uint32_t c, place = 0, page = GET(k->page);
        cue = !rrp_peek_word(p + SS_PL_READER, &r) && r && flag(p + SS_PL_AUTOSET) && (c = CALL(uint32_t (*)(uint32_t, int), A_PR_GETCUE)(r, 0)) && !rrp_peek_word(c + SS_CUE_AT, &place) && (int32_t)place >= 0
              && here(k, page ? kp_byte_of(d, page, (int32_t)place, GET(k->size)) : 0) && (page || GET(k->state) == KP_WHOLE);
        if (!cue && !alone) return 0;            /* the DJ has moved the cue: the load would set it anew */
    }
    if (!cue && !here(k, 0)) return 0;
    if (kp_loop(d, &in, &out)) CALL(int (*)(uint32_t, int, int), DJ_LOOPEXIT)(dj, d, 0);
    if (cue) CALL(int (*)(uint32_t, int, int), DJ_CUEBACK)(dj, d, 0); else CALL(void (*)(uint32_t, int32_t, int), A_PL_SETPOS)(p, 0, 0);
    SET(g_jumped[d], xrr_now_ms());
    xrr_log("KEEP deck %d: TRACK SEARCH back from %d ms to %s in memory, no load", d + 1, at, cue ? "its cue" : "0:00");
    return 1;
}
int xrr_keep_track(int d, int by)
{
    struct rrp_transport t; uint32_t state, id, new_id, seen, p; int kind, its;
    if ((unsigned)d > 1 || !GET(g_want) || rrp_deck_rec(d, &state, &kind, &id) || state != RRP_DECK_LOADED || rrp_loads_now(d, &its, &new_id) == RRP_LOADS) return 0;
    struct kp_song *k = kp_of(d, 0); int sign = xrr_keep_state(d) == KEEP_ALONE, alone = sign && !(k && (GET(k->back) > 0 || GET(k->seen) > 0));
    int known = !rrp_deck_transport(d, &t, &seen); long now = xrr_now_ms();
    if (by < 0 && k && known && t.elapsed_ms > NEAR_MS && (p = player_of(d)) && jump(d, p, k, alone, t.elapsed_ms)) return 1;
    if (alone && kp_plays(d)) {
        const struct xrr_warn w = { d ? "track 2" : "track 1", XRR_WARN_INFO, d + 1, (k ? GET(k->kind) : kind) == 3 ? "USB 2 IS OUT" : "USB 1 IS OUT", "TRACK SEARCH would stop this song. LOAD another one.", 4000 };
        xrr_warn_say(&w); return 1;
    }
    if (by < 0 && GET(g_jumped[d]) && now - GET(g_jumped[d]) < NEAR_MS) *(volatile uint32_t *)(uintptr_t)(TS_WORK + TS_WORK_SIZE * (unsigned)d + TS_WORK_PRESS) = CALL(uint32_t (*)(void), TS_TIME)();
    return 0;
}

static int key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)       /* a build without ../autoplay: else track_keys.c asks, after the list the song came from */
{
    static volatile int cap[2][2]; (void)b;
    if ((id != RRP_KEY_TRACKFWD && id != RRP_KEY_TRACKREV) || ch < 1 || ch > 2) return 0;
    int d = (int)ch - 1, fwd = id == RRP_KEY_TRACKFWD;
    return rrp_press(&cap[d][fwd], op, op == RRP_OP_DOWN && !(xrr_automix_deck && xrr_automix_deck(d)) && xrr_keep_track(d, fwd ? 1 : -1));
}
static int known(void)
{
    static const uint32_t W[][2] = { KEEP_JUMP_CODE }; uint32_t v;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++)
        if (rrp_peek_word(W[i][0], &v) || v != W[i][1]) { xrr_log("KEEP TRACK SEARCH back stays a load: 0x%x is not the known one", (unsigned)W[i][0]); return 0; }
    return 1;
}
void xrr_keep_keys(int on)
{
    if (on && !g_known) {
        g_known = known() ? 1 : -1;
        if (g_known > 0) { if (xrr_track_keys) xrr_track_keys(); else if (xrr_onkey_install() || xrr_onkey_claim(key)) g_known = -1; }
    }
    SET(g_want, on && g_known > 0);
}
