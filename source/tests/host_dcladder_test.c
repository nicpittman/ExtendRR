/* host_dcladder_test.c -- ExtendRR: what goes first when 3 or 4 decks are too much (src/mods/deckc/dc_ladder.h). Only the rule.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include "host.h"
#include "../src/mods/deckc/dc_ladder.h"

static struct dl L; static struct dl_in I;
static void world(int what) { memset(&L, 0, sizeof L); memset(&I, 0, sizeof I); I.ms = 1000000; I.what = (uint8_t)what; I.bpm = 12600; I.room = 1; }
#define PLAYS(x, room, ph) (I.d[x] = (struct dl_deck){ .song = 1, .plays = 1, .heard = room, .up = room, .phones = ph, .touched = I.ms })
#define STANDS(x, ago) (I.d[x] = (struct dl_deck){ .song = 1, .touched = I.ms - (ago) })
/* what deckc.c does with a step, as far as the rule sees it */
static struct dl_do done(struct dl_do o)
{
    if (o.step == DL_LOOP) I.d[o.deck].loops = 1;
    if (o.step == DL_PLAIN) I.d[o.deck].plain = 0;
    if (o.step == DL_ON) I.d[o.deck].loops = 0;
    if (o.step == DL_PAUSE) I.d[o.deck].plays = I.d[o.deck].heard = I.d[o.deck].loops = 0;
    if (o.step == DL_UNLOAD) I.d[o.deck].song = 0;
    return o;
}
/* a look every 250 ms for so long, as the guard has it. The steps as letters: w waits, ! warning, p plain, L loop, P pause, > goes on, u unloads, s smaller; the deck, 3 or 4 */
static char S_[400]; static long T_[100]; static int N_;
static const char *looks(int ms, int bad, int waits)
{
    static const char C[] = ".w!pLusP>="; int n = 0; N_ = 0;
    for (; ms > 0; ms -= 250) {
        const struct dl_do o = done(dl_step(&L, &I, bad, waits));
        if (o.step != DL_NOTHING && N_ < 100) { T_[N_++] = I.ms; n += snprintf(S_ + n, sizeof S_ - (size_t)n, "%c%s", C[o.step], o.deck < 0 ? "" : o.deck ? "4" : "3"); }
        I.ms += 250;
    }
    S_[n] = 0;
    return S_;
}
#define IS(s, want) (!strcmp(s, want))
int main(void)
{
    char t[200];
    world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0);
    CHECK(IS(looks(20000, DL_CALM, 1), ""), "L1 nothing is too much: nothing happens, no warning");
    /* the whole ladder, slowly */
    snprintf(t, sizeof t, "L2 the whole ladder: %s", looks(20000, DL_MUCH, 1)); CHECK(IS(S_, "w!4L4!3L3P4P3"), t);
    CHECK(T_[1] - T_[0] == DL_SEE_MS && T_[2] - T_[1] == DL_SEE_MS && T_[3] - T_[2] == DL_SEE_MS, "L2 after each step it is seen for 1.5 s whether it helped");
    CHECK(T_[5] - T_[4] == DL_SEE_MS + 250 && T_[6] - T_[5] >= DL_SEE_MS + 250, "L2 a pause only after two more looks that say too much, with all of ours in the loop");
    CHECK(IS(looks(20000, DL_MUCH, 1), ""), "L2 decks 1 and 2 are never chosen: with nothing of ours left there is no step any more");
    /* close to it is a reason to loop, never to pause */
    world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); snprintf(t, sizeof t, "L3 close to a gap for a minute: %s, and no pause", looks(60000, DL_NEAR, 0)); CHECK(IS(S_, "!4L4!3L3"), t);
    /* it helps at once */
    world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); looks(250, DL_NEAR, 0); CHECK(IS(S_, "!4") && L.warned == 1 + DL_POWER && L.named == 1, "L4 the first sign: only the warning, and it names deck 4"); looks(2750, DL_CALM, 0); CHECK(L.warned, "L4 it stays for a moment");
    looks(750, DL_CALM, 0); CHECK(!L.warned && L.named < 0, "L4 and goes by itself when it was calm for 3 s");
    /* heard already */
    world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); I.urgent = 1; looks(500, DL_MUCH, 1); CHECK(IS(S_, "L4"), "L5 a gap was heard: the loop at once, no warning first, nothing else"); looks(1000, DL_MUCH, 1); snprintf(t, sizeof t, "L5 another one: %s", S_); CHECK(IS(S_, "L3P4"), t);
    { struct dl_do o; world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); I.urgent = 1; I.d[0].loops = I.d[1].loops = 1; o = dl_step(&L, &I, DL_MUCH, 0); CHECK(o.step == DL_PAUSE && o.deck == 1 && o.fade_ms == DL_SOON_MS, "L5 a gap while both loop: deck 4 is paused, faded out in 60 ms");
      world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); I.d[0].loops = I.d[1].loops = 1; dl_step(&L, &I, DL_MUCH, 0); I.ms += 250; o = dl_step(&L, &I, DL_MUCH, 0); CHECK(o.step == DL_PAUSE && o.deck == 1 && o.fade_ms == 476, "L5 no gap: it fades out over a beat of 126 BPM"); }
    /* who goes first */
    world(DL_POWER); PLAYS(0, 0, 1); PLAYS(1, 1, 0); looks(2000, DL_MUCH, 0); CHECK(IS(S_, "!3L3"), "L6 the room hears deck 4 and not deck 3: deck 3 goes into the loop");
    world(DL_POWER); PLAYS(0, 0, 0); PLAYS(1, 0, 1); looks(2000, DL_MUCH, 0); CHECK(IS(S_, "!3L3"), "L6 neither is in the room: the one in the headphones stays"); world(DL_POWER); PLAYS(0, 0, 1); PLAYS(1, 0, 1); looks(2000, DL_MUCH, 0); CHECK(IS(S_, "!4L4"), "L6 both in the headphones: deck 4");
    world(DL_POWER); PLAYS(0, 1, 0); looks(4000, DL_MUCH, 0); CHECK(IS(S_, "!3L3P3"), "L6 deck 3 alone: the same ladder");
    world(DL_POWER); STANDS(0, 100000); PLAYS(1, 1, 0); looks(4000, DL_MUCH, 0); CHECK(IS(S_, "!4L4P4"), "L6 a song that only stands takes no time of the processor: it is not touched");
    /* Master Tempo that nobody misses */
    world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); I.d[0].plain = 1; looks(3250, DL_MUCH, 0); CHECK(IS(S_, "!4p3L4"), "L7 Master Tempo of deck 3 does next to nothing: it goes before a deck has to loop");
    /* one that cannot loop */
    world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); I.d[1].cannot = 1; looks(6000, DL_MUCH, 0); snprintf(t, sizeof t, "L8 deck 4 has no loop to go into, it has only just begun: %s", S_); CHECK(IS(S_, "!3L3P4P3"), t);
    world(DL_POWER); PLAYS(0, 1, 0); I.d[0].cannot = 1; I.urgent = 1; looks(250, DL_MUCH, 0); CHECK(IS(S_, ""), "L8 and a gap was heard: one gap is no reason to pause a deck that could not loop"); looks(750, DL_MUCH, 0); CHECK(IS(S_, "P3"), "L8 but the second one is, half a second later"); world(DL_POWER); PLAYS(0, 1, 0); I.d[0].cannot = 1; looks(10000, DL_NEAR, 0); CHECK(IS(S_, ""), "L8 only close to a gap: it plays on");
    /* the way back */
    world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); I.urgent = 1; looks(250, DL_MUCH, 0); I.urgent = 0; I.room = 0; looks(60000, DL_CALM, 0); CHECK(IS(S_, ""), "L9 calm, but there is less left than the deck needs: it stays in the loop"); I.room = 1; looks(250, DL_CALM, 0); CHECK(IS(S_, ">4"), "L9 there is room: it goes on");
    long wait[5]; for (int k = 0; k < 5; k++) { I.urgent = 1; looks(250, DL_MUCH, 0); I.urgent = 0; long from = I.ms; looks(100000, DL_CALM, 0); wait[k] = N_ ? T_[0] - from : -1; I.ms = T_[0] + 5000; }
    snprintf(t, sizeof t, "L9 too much again right after it each time: it waits longer, %ld, %ld, %ld, %ld s", wait[0] / 1000, wait[1] / 1000, wait[2] / 1000, wait[3] / 1000); CHECK(wait[0] == 16000 && wait[1] == 60000 && wait[2] == 60000 && wait[4] == 60000, t);
    looks(310000, DL_CALM, 0); I.urgent = 1; looks(250, DL_MUCH, 0); I.urgent = 0; long from = I.ms; looks(10000, DL_CALM, 0); CHECK(IS(S_, ">4") && T_[0] - from == DL_ON_MS, "L9 five good minutes later it is 4 s again");
    world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); I.d[0].loops = I.d[1].loops = 1; looks(12000, DL_CALM, 0); CHECK(IS(S_, ">3>4") && T_[1] - T_[0] >= DL_ON_MS, "L9 both loop: deck 3 goes on, and deck 4 only after another while"); world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); I.d[0].loops = 2; I.d[1].loops = 1; looks(12000, DL_CALM, 0); CHECK(IS(S_, ""), "L9 one at a time");
    /* on its way out, and it is too much again: it stays */
    world(DL_POWER); PLAYS(0, 1, 0); I.urgent = 1; looks(250, DL_MUCH, 0); I.urgent = 0; looks(4250, DL_CALM, 0); CHECK(IS(S_, ">3"), "L12 it goes on at the end of the round"); I.d[0].loops = 2; { const struct dl_do o = dl_step(&L, &I, DL_NEAR, 0); CHECK(o.step == DL_STAY && o.deck == 0 && L.wait == 4 * DL_ON_MS, "L12 close to a gap before that: it stays in the loop, and the next try comes later"); }
    /* full, and the sound shows nothing of it */
    world(DL_POWER); PLAYS(0, 1, 0); PLAYS(1, 1, 0); looks(60000, DL_FULL, 1); CHECK(IS(S_, "!4") && L.warned == 1 + DL_POWER, "L13 the processor is full for a minute, the sound is fine: a warning that stays, and nothing else"); looks(3250, DL_CALM, 0); CHECK(!L.warned, "L13 it goes when there is room again");
    /* memory */
    world(DL_MEMORY); PLAYS(0, 1, 0); PLAYS(1, 1, 0); I.urgent = 1; looks(60000, DL_MUCH, 0); snprintf(t, sizeof t, "L10 memory is short for a minute and both play: %s", S_); CHECK(IS(S_, "s!4") && L.warned == 1 + DL_MEMORY, t);
    world(DL_MEMORY); STANDS(0, 61000); PLAYS(1, 1, 0); looks(250, DL_MUCH, 0); CHECK(IS(S_, "u3"), "L10 one that stands and was not touched for a minute is unloaded first"); world(DL_MEMORY); STANDS(0, 61000); STANDS(1, 61000); looks(2000, DL_MUCH, 0); CHECK(IS(S_, "u4u3"), "L10 deck 4 before deck 3");
    int ok = 1; for (int k = 0; k < 4; k++) { world(DL_MEMORY); STANDS(0, k == 3 ? 50000 : 90000); if (k == 0) I.d[0].up = 1; if (k == 1) I.d[0].phones = 1; if (k == 2) I.d[0].hand = 1; looks(5000, DL_MUCH, 0); ok &= !strchr(S_, 'u'); } CHECK(ok, "L10 not with its volume up, in the headphones, under the hands, or touched in the last minute");
    /* every state */
    ok = 1; for (int k = 0; k < 4096; k++) { world(k & 1); I.urgent = (uint8_t)(k >> 1 & 1); for (int x = 0; x < 2; x++) { const int b = k >> (2 + 5 * x) & 31; I.d[x] = (struct dl_deck){ .song = b != 0, .plays = b & 1, .heard = (b & 3) == 3, .up = b >> 1 & 1, .phones = b >> 2 & 1, .loops = (b & 9) == 9, .cannot = (b & 17) == 17 }; }
        const struct dl_in was = I; memset(&L, 0, sizeof L); const struct dl_do o = dl_step(&L, &I, DL_MUCH, 0); const struct dl_deck *g = &was.d[o.deck < 0 ? 0 : o.deck], *e = &was.d[!o.deck];
        if (o.step == DL_LOOP) ok &= g->plays && !g->loops && !g->cannot && !(g->heard && e->plays && !e->heard && !e->loops && !e->cannot);
        if (o.step == DL_PAUSE) ok &= g->plays && was.what == DL_POWER && was.urgent && (g->loops || g->cannot) && !(e->plays && !e->loops && !e->cannot);
        if (o.step == DL_UNLOAD) ok &= !g->plays && was.what == DL_MEMORY; }
    CHECK(ok, "L11 in every state: nothing is paused while one of ours could still loop, no silent one stays while a heard one gives way, one that plays is never unloaded, and memory pauses nothing");
    RESULT();
}
