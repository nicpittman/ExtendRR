/* host_gate_test.c -- ExtendRR: host test of src/mods/hotcue/gate.c and cue.c, a hot cue that plays while its pad is held,
 * against a small stand-in player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in does what the player's code does with a pad (rr108.h "hot cues under the pads"): a press plays the cue under
 * it, letting go of one of two calls the other one, letting go of the last does nothing. PLAY starts or pauses. See tests/host.h.
 */
#include "host.h"
#include <sys/wait.h>
#include "../src/abi/rr108.h"
static long t_getter_play(void *pe, int ch), t_getter_slip(void *pe, int ch);
static int t_pause(void *dj, int ch, int brake, int sound, int c);
static void t_setpos(void *pl, long pos, int flag);
#undef A_PE_ISPLAY
#undef A_PE_ISSLIPON
#undef A_DJ_PAUSE
#undef A_PL_SETPOS
#define A_PE_ISPLAY ((uintptr_t)t_getter_play)
#define A_PE_ISSLIPON ((uintptr_t)t_getter_slip)
#define A_DJ_PAUSE ((uintptr_t)t_pause)
#define A_PL_SETPOS ((uintptr_t)t_setpos)
#include "../src/mods/hotcue/cue.c"
#include "../src/mods/hotcue/gate.c"

/* ------------------------------ the stand-in ------------------------------ */
#define P_NAME "gate_cue"
#define P_CODE GATE_CODE
#include "host_hotcue.h"
static int p_bad_args, p_stuck;
static long t_getter_play(void *pe, int ch) { (void)pe; return p[ch].play; }
static long t_getter_slip(void *pe, int ch) { (void)pe; return p[ch].slip; }
static int t_pause(void *dj, int ch, int brake, int sound, int c)
{
    if (dj != (void *)(uintptr_t)DJ || brake || sound != 1 || c) p_bad_args++;
    p[ch].pauses++; if (!p_stuck) p[ch].play = 0; return 1;
}
static void t_setpos(void *pl, long pos, int flag) { int d = pl == (void *)(uintptr_t)(PLA + 0x1000); if (flag || (!d && pl != (void *)(uintptr_t)PLA)) p_bad_args++; p[d].sets++; p[d].pos = pos; }
static void cue_play(int d, int pad) { int c = pad + 1 + (p[d].bank ? 4 : 0); if (p[d].cue[c] < 0) { p[d].cue[c] = p[d].pos; return; } if (p[d].deaf) return; if (p[d].wait) return; p[d].pos = p[d].cue[c]; p[d].play = 1; }
static int g_shift_down[2];
/* one event: first ours, as in the player, then the player's own, if we did not keep it. 1 = kept */
static int ev(unsigned id, int d, unsigned op)
{
    int kept = p_key ? p_key(id, (unsigned)d + 1, op, NULL) : 0;
    if (id == RRP_KEY_SHIFT) g_shift_down[d] = op == RRP_OP_DOWN;
    if (kept) return 1;
    if (id == RRP_KEY_PLAY && op == RRP_OP_DOWN) p[d].play = !p[d].play;
    if (id == RRP_KEY_CUE && op == RRP_OP_DOWN) { p[d].play = 0; p[d].pos = p[d].cue[0]; }
    if (id < RRP_KEY_PAD1 || id > RRP_KEY_PAD4 || p[d].mode > 1) return 0;
    int pad = (int)(id - RRP_KEY_PAD1), i = 0;
    if (op == RRP_OP_DOWN) { p[d].pad[p[d].n++] = pad; if (g_shift_down[d]) p[d].cue[pad + 1] = -1; else cue_play(d, pad); }
    else if (op == RRP_OP_UP || op == RRP_OP_CANCEL) {
        while (i < p[d].n && p[d].pad[i] != pad) i++;
        for (; i < p[d].n - 1; i++) p[d].pad[i] = p[d].pad[i + 1];
        if (p[d].n) p[d].n--;
        if (p[d].n && p[d].play) cue_play(d, p[d].pad[p[d].n - 1]);
    }
    return 0;
}
static void fresh(void)
{
    for (int d = 0; d < 2; d++) { memset(&p[d], 0, sizeof p[d]); p[d].track = 11 + (unsigned)d; p[d].pos = 5000000; for (int c = 0; c < 9; c++) p[d].cue[c] = 1000000 * (c + 1) + 77 + 1000 * d; p[d].cue[4] = -1; }
    p_on = p_mods = 1; p_stuck = p_lost = 0;
}
static int stands_at(int d, long at) { return !p[d].play && p[d].pos == at; }
static void run(int d, long n) { if (p[d].play) p[d].pos += n; }

int main(void)
{
    int ok = each_word_refused(gate_init, "GATE_REFUSED");
    CHECK(ok, "R1 each word of the player, changed alone: refused, one line in the log");
    fresh(); p_on = 0;
    CHECK(!gate_init(), "R2 all as known: ready");
    gate_poll(); CHECK(!p_key, "S1 switched off: it does not even listen to the keys");
    p_on = 1; gate_poll(); CHECK(p_key != NULL, "S2 switched on while the player runs: the keys are connected");

    fresh(); DN(PAD(1), 0); int went = p[0].play; run(0, 30000); UP(PAD(1), 0);
    CHECK(went && stands_at(0, p[0].cue[2]) && p[0].pauses == 1 && p[0].sets == 1, "G1 held: it plays. Let go: it stands at that hot cue again");
    DN(PAD(1), 0); run(0, 9000); ev(PAD(1), 0, RRP_OP_HOLD); ev(PAD(1), 0, RRP_OP_CANCEL);
    CHECK(stands_at(0, p[0].cue[2]) && p[0].pauses == 2, "G2 again, and held long (the player sends another release then): the same");
    fresh(); p[1].bank = 1; DN(PAD(3), 1); run(1, 30000); UP(PAD(3), 1);
    CHECK(stands_at(1, p[1].cue[8]) && !p[0].pauses && !p[0].sets, "G3 deck 2, bank E to H: hot cue H of that deck, deck 1 is not touched");
    ok = 1; for (int i = 0; i < 50; i++) { fresh(); DN(PAD(0), 0); UP(PAD(0), 0); ok &= stands_at(0, p[0].cue[1]); }
    CHECK(ok, "G4 let go at once, 50 times: never left playing");

    fresh(); DN(PAD(0), 0); run(0, 500); DN(PAD(1), 0); run(0, 500); UP(PAD(1), 0); int on = p[0].play && !p[0].pauses; run(0, 500); UP(PAD(0), 0);
    CHECK(on && stands_at(0, p[0].cue[1]), "P1 two pads, the second let go first: it goes on with the first, and stops there");
    fresh(); DN(PAD(0), 0); DN(PAD(1), 0); UP(PAD(0), 0); on = p[0].play && !p[0].pauses; UP(PAD(1), 0);
    CHECK(on && stands_at(0, p[0].cue[2]), "P2 the first let go first: it goes on, and stops at the second");
    fresh(); DN(PAD(0), 0); DN(PAD(3), 0); UP(PAD(3), 0); UP(PAD(0), 0);
    CHECK(stands_at(0, p[0].cue[1]) && p[0].cue[4] >= 0, "P3 the second pad was empty, the player stores a hot cue there: still stops at the first");

    fresh(); DN(PAD(0), 0); run(0, 100); int k1 = DN(RRP_KEY_PLAY, 0), k2 = UP(RRP_KEY_PLAY, 0); on = p[0].play; UP(PAD(0), 0);
    CHECK(k1 && k2 && on && p[0].play && !p[0].pauses, "K1 PLAY while it is held: kept from the player, press and release, and the deck plays on after the pad");
    CHECK(!DN(RRP_KEY_PLAY, 0) && !UP(RRP_KEY_PLAY, 0) && !p[0].play, "K2 the next PLAY is the player's: pause");
    fresh(); DN(PAD(0), 0); CHECK(!DN(RRP_KEY_PLAY, 1) && p[1].play, "K3 PLAY of the other deck is the player's"); UP(RRP_KEY_PLAY, 1); UP(PAD(0), 0);
    fresh(); DN(PAD(0), 0); int c = DN(RRP_KEY_CUE, 0); UP(RRP_KEY_CUE, 0); UP(PAD(0), 0);
    CHECK(!c && stands_at(0, p[0].cue[0]) && !p[0].pauses && !p[0].sets, "K4 CUE while it is held: the player's, it stays at the CUE point");
    fresh(); DN(PAD(0), 0); DN(RRP_KEY_CUE, 0); UP(RRP_KEY_CUE, 0); DN(RRP_KEY_CUE, 0); p[0].play = 1; UP(PAD(0), 0);
    CHECK(p[0].play && !p[0].pauses, "K4b then CUE is held to listen from the CUE point: letting go of the pad does not stop that"); UP(RRP_KEY_CUE, 0);
    fresh(); DN(PAD(0), 0); DN(RRP_KEY_HOTCUE, 0); p[0].bank = 1; UP(RRP_KEY_HOTCUE, 0); UP(PAD(0), 0);
    CHECK(p[0].play && !p[0].pauses && !p[0].sets, "K5b HOT CUE pressed, the pads are E to H now: it never goes to E");
    fresh(); DN(PAD(0), 0); DN(RRP_KEY_BEATLOOP, 0); p[0].mode = 2; UP(RRP_KEY_BEATLOOP, 0); UP(PAD(0), 0);
    CHECK(p[0].play && !p[0].pauses, "K5 another pad mode while it is held: nothing is stopped");

    fresh(); p[0].play = 1; DN(PAD(0), 0); UP(PAD(0), 0); CHECK(p[0].play && !p[0].pauses, "N1 the deck plays already: a hot cue as always");
    fresh(); DN(PAD(3), 0); UP(PAD(3), 0); CHECK(!p[0].play && p[0].cue[4] == 5000000 && !p[0].pauses && !p[0].sets, "N2 an empty pad: a hot cue is stored, nothing else");
    fresh(); p[0].slip = 1; DN(PAD(0), 0); UP(PAD(0), 0); CHECK(!p[0].pauses, "N3 SLIP is on: the player's own way");
    fresh(); DN(PAD(0), 0); p[0].slip = 1; UP(PAD(0), 0); CHECK(!p[0].pauses, "N4 SLIP switched on while it is held: the same");
    fresh(); DN(RRP_KEY_SHIFT, 0); DN(PAD(0), 0); UP(PAD(0), 0); UP(RRP_KEY_SHIFT, 0); CHECK(p[0].cue[1] == -1 && !p[0].pauses && !p[0].sets, "N5 SHIFT + pad: the player deletes the hot cue, nothing else");
    fresh(); DN(PAD(0), 0); run(0, 100); DN(RRP_KEY_SHIFT, 0); DN(PAD(1), 0); UP(PAD(1), 0); UP(RRP_KEY_SHIFT, 0); on = p[0].play; UP(PAD(0), 0);
    CHECK(on && p[0].cue[2] == -1 && stands_at(0, p[0].cue[1]), "N5b another hot cue deleted while one is held: the held one plays on, and stops when it is let go");
    fresh(); DN(PAD(0), 0); DN(RRP_KEY_SHIFT, 0); DN(PAD(1), 0); UP(RRP_KEY_SHIFT, 0); UP(PAD(0), 0); on = p[0].play; UP(PAD(1), 0);
    CHECK(!on && p[0].pauses == 1, "N5d the same, the held one let go first: it stops there and then");
    fresh(); p[0].play = 1; DN(PAD(0), 0); DN(RRP_KEY_PLAY, 0); UP(RRP_KEY_PLAY, 0); DN(PAD(1), 0); UP(PAD(1), 0); on = p[0].play; UP(PAD(0), 0);
    CHECK(stands_at(0, p[0].cue[1]), "N5c a pad from before is still down: the last one that comes up stops it");
    fresh(); DN(RRP_KEY_SHIFT, 1); DN(PAD(0), 0); run(0, 100); on = p[0].play; UP(PAD(0), 0); UP(RRP_KEY_SHIFT, 1);
    CHECK(on && stands_at(0, p[0].cue[1]), "N5e the other deck's SHIFT is held: for the player that is a pad without SHIFT, and so for us");
    ok = 1; for (int m = 2; m <= 4; m++) { fresh(); p[0].mode = m; DN(PAD(0), 0); p[0].play = 1; UP(PAD(0), 0); ok &= p[0].play && !p[0].pauses; } CHECK(ok, "N6 beat loop, slip loop, beat jump: not touched");
    fresh(); p[0].stems = 1; DN(PAD(0), 0); p[0].play = 1; UP(PAD(0), 0); CHECK(!p[0].pauses, "N7 the pads belong to the stems: not touched");
    fresh(); DN(PAD(0), 0); p[0].track = 99; UP(PAD(0), 0); CHECK(p[0].play && !p[0].pauses, "N8 another track was loaded meanwhile: nothing is stopped");
    fresh(); p[0].deaf = 1; DN(PAD(0), 0); UP(PAD(0), 0); gate_poll(); CHECK(p[0].pos == 5000000 && !p[0].pauses && !p[0].sets, "N9 the player ignored the pad, the deck never moved: it stays where it is");
    fresh(); p_mods = 0; DN(PAD(0), 0); UP(PAD(0), 0); int m0 = p[0].pauses; p_mods = 1; p_on = 0; DN(PAD(0), 0); UP(PAD(0), 0); CHECK(!m0 && !p[0].pauses, "N10 All mods OFF, or this one: a hot cue plays on as always");
    fresh(); DN(PAD(0), 0); p_on = 0; gate_live(0); UP(PAD(0), 0); CHECK(stands_at(0, p[0].cue[1]), "N11 switched off while a pad is down: that one still stops");

    fresh(); p[0].wait = 1; DN(PAD(0), 0); UP(PAD(0), 0); p[0].play = 1; p[0].pos = 7; gate_poll();
    CHECK(stands_at(0, p[0].cue[1]) && log_has("started only after the release"), "L1 the player began only after the release (it waited for SYNC): stopped then");
    fresh(); p[0].wait = 1; DN(PAD(0), 0); UP(PAD(0), 0); DN(RRP_KEY_PLAY, 0); gate_poll(); CHECK(p[0].play && !p[0].pauses, "L2 PLAY right after the release: that counts, it plays on"); UP(RRP_KEY_PLAY, 0);
    fresh(); DN(PAD(0), 0); UP(PAD(0), 0); later(700); p[0].play = 1; gate_poll(); gate_poll(); CHECK(p[0].play, "L3 started by something else 0.7 s later: not ours");
    fresh(); p_stuck = 1; DN(PAD(0), 0); UP(PAD(0), 0); CHECK(!p[0].sets && log_has("it did NOT stop"), "L4 the player does not stop: its position is not moved, the log says it"); later(700); gate_poll();
    fresh(); p_lost = 1; DN(PAD(0), 0); UP(PAD(0), 0); CHECK(p[0].play && !p[0].pauses && log_has("engine is not where it should be"), "L5 the engine is not where it should be: nothing is called"); later(700); gate_poll();
    CHECK(!p_bad_args, "L6 every call had the engine, the deck and the values of the player's own `pause`");
    CHECK(h_nlog < 200, "L7 the log stays short (every 50th after the first 20)");
    RESULT();
}
