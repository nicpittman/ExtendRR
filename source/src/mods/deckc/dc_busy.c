/* dc_busy.c -- ExtendRR, decks 3 and 4: too much at once. The warning and the emergency loop (../decks/xd_hold.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * dc_ladder.h says what comes next, guard() in deckc.c does it, and here is what the deck, the DJ's hands and the screen make of it.
 *
 * The loop ends automatically at the end of a round. A hand is faster: PLAY, CUE, CALL and LOAD end it by themselves, for they stop or move the song. What
 * needs the song under it (hot cue, jump, loop, pads, the song to a real deck, a hand on the wheel) asks for it back at once, and is done as soon as it is there,
 * about a quarter of a second later. RELOOP/EXIT only ends it, unless the DJ's own loop runs too.
 *
 * All of it with the lock, on the thread that keeps the decks in time.
 */
#include "deckc_int.h"
#pragma weak xd_hold                             /* an engine without it: then the ladder has no such step */
#pragma weak xd_hold_on
#pragma weak xd_hold_go

#define TAKES_MS  60                             /* so long after the order the loop has to be there: the audio thread takes it with its next block */
#define HAND_MS   2000                           /* the song is not back by then: it is put there, with a gap */
#define TRY_MS    1000                           /* there was no loop to go into: ask again after so long */
#define LONG_MS   20000                          /* it waits for so long for room: say what helps */
#define B D.busy

int dc_busy_cannot(void) { return !xd_hold || !xd_hold_on || !xd_hold_go || (B.no_at && D.in.ms - B.no_at < TRY_MS); }
int dc_busy_loop(const char *why, int brings)
{
    if (dc_busy_cannot()) return -1;
    const int rc = xd_hold(D.n);
    if (rc) { B.no_at = D.in.ms; xrr_log("DECKC deck %d has no loop to go into (%d): %s", D.n + 3, rc, rc == XD_W_NOT_YET ? "it has only just begun" : rc == XD_W_MEMORY ? "no memory for it" : "a hand or a jump has it"); return -1; }
    B.loops = 1; B.warned = 0; B.since = D.key_at = D.in.ms; B.beats = B.rounds = 0; B.seen = 0; B.n = 0; B.brings = brings; B.end = "at the end of a round";
    snprintf(B.why, sizeof B.why, "%s", why);
    return 0;
}
void dc_busy_ends(int at_end)                    /* at the end of this round; 0: no, it stays */
{
    if (!B.loops || !xd_hold_go || xd_hold_go(D.n, at_end ? XD_AT_END : XD_STAY)) return;
    B.loops = at_end ? 2 : 1;
}
static void at_once(const char *who) { if (!B.hand_at) { B.hand_at = D.in.ms; B.end = who; } xd_hold_go(D.n, XD_NOW); }
int dc_busy_key(const struct dc_cmd *c)          /* 1 = it is done when the song is back */
{
    if (!B.loops) return 0;
    switch (c->op) {
    case DC_C_PLAY: B.end = "by PLAY"; B.n = 0; return 0;
    case DC_C_CUE: case DC_C_CALL: B.end = "by a cue point"; B.n = 0; return 0;
    case DC_C_LOAD: case DC_C_EJECT: B.end = "the song was changed"; B.n = 0; return 0;
    case DC_C_SEARCH: if (c->v) at_once("by SEARCH"); return 0;          /* it asks again until it can (dc_search_run) */
    case DC_C_SLIP: if (!c->v) { for (int i = 0; i < B.n; i++) if (B.wait[i].op == DC_C_SLIP) B.n = i; return 0; }          /* let go before it could begin */
        break;
    case DC_C_EXIT: if (D.in.loop != 2) { at_once("by RELOOP/EXIT"); return 1; }
        break;
    case DC_C_HOT: case DC_C_LOOP: case DC_C_JUMP: case DC_C_IN: case DC_C_OUT: case DC_C_SIZE: case DC_C_BEGIN: case DC_C_GIVE: break;
    default: return 0;
    }
    if (B.n < (int)(sizeof B.wait / sizeof *B.wait)) B.wait[B.n++] = *c;
    at_once("by a button");
    return 1;
}
void dc_busy_hand(void) { if (B.loops) at_once("by a hand on the wheel"); }
/* Every 10 ms. -> 1 = c is a command that waited for the song and can be done now */
int dc_busy_look(struct dc_cmd *c)
{
    struct xd_hold_look o; const int on = B.loops && xd_hold_on(D.n, &o);
    if (on) { B.seen = 1; B.beats = o.beats; B.rounds = o.rounds; }
    if (on && B.hand_at && D.in.ms - B.hand_at > HAND_MS) { B.end = "by a hand, and the song had to be put back with a gap"; xd_seek(D.n, D.x.pos); B.hand_at = D.in.ms; }
    if (B.loops && !on && (B.seen || D.in.ms - B.since > TAKES_MS)) {
        if (B.seen) xrr_log("DECKC the emergency loop of deck %d is over after %d ms, %d rounds of %d beats, %s. It began because of: %s", D.n + 3, (int)(D.in.ms - B.since), B.rounds, B.beats, B.end, B.why);
        else { B.no_at = D.in.ms; xrr_log("DECKC the emergency loop of deck %d did not begin", D.n + 3); }
        B.loops = 0; B.hand_at = 0;
    }
    if (B.loops || !B.n) return 0;
    *c = B.wait[0]; B.n--; memmove(B.wait, B.wait + 1, sizeof B.wait - sizeof *B.wait);
    return D.x.state == XD_PLAYING;              /* it stopped meanwhile: the button was for the song that played */
}
void dc_busy_new(void) { memset(&B, 0, sizeof B); }
/* The line. 0 = nothing to say, 1 = calm, 2 = a warning. What it says is written for the deck itself */
int dc_busy_words(char *o, unsigned n)
{
    const int k = D.n + 3;
    if (B.loops) {
        char l[24] = "loops";
        if (B.beats >= 4) snprintf(l, sizeof l, "loops %d bar%s", B.beats / 4, B.beats > 4 ? "s" : ""); else if (B.beats) snprintf(l, sizeof l, "loops %d beats", B.beats);
        if (B.loops == 2) snprintf(o, n, "Deck %d continues after this round", k);
        else if (D.in.view && B.short_of && D.in.ms - B.since > LONG_MS) snprintf(o, n, "Deck %d loops: too busy. Close %s View", k, D.in.view == 2 ? "VJ" : "CDJ");
        else snprintf(o, n, "Deck %d %s, ends automatically", k, l);
        return 1;
    }
    if (B.warned == 1 + DL_MEMORY) { snprintf(o, n, "Memory is low: no new song for now"); return 2; }
    if (B.warned) { snprintf(o, n, "Getting busy: Deck %d may loop", k); return 2; }
    return 0;
}
