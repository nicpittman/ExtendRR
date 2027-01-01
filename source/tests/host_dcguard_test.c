/* host_dcguard_test.c -- ExtendRR: host test of deck C's guard (src/mods/deckc/dc_guard.c) with the numbers of a real player.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The nine parts with 3 decks of the deck test must run through without a word, the three with 4 decks must be stopped. Then
 * each fault alone, and what looks like one and is none: a hot cue, the end of a song, a hiccup before the first song.
 */
#include <stdio.h>
#include <string.h>
#ifndef GUARD
#define GUARD "../src/mods/deckc/dc_guard.c"
#endif
#include GUARD

static int fails, checks;
#define CHECK(c, ...) do { checks++; int ok = (c); if (!ok) fails++; printf(ok ? "PASS " : "FAIL "); printf(__VA_ARGS__); printf("\n"); } while (0)
static struct dc_guard G; static struct xd_diag D0; static struct xd_real R[2]; static int g_mb; static char why[52];
static void fine(void)
{
    memset(&D0, 0, sizeof D0); memset(why, 0, sizeof why); g_mb = 204;
    D0.blocks = 172; D0.least = 76; D0.gap_us = 1620; D0.tempo_least[0] = 1376; D0.tempo_least[1] = 1441;
    for (int i = 0; i < 2; i++) R[i] = (struct xd_real){ 754110, 1500, 1, 1, 0, 0 };
}
static int look(int song) { return dc_guard(&G, song, &D0, R, g_mb, DC_HOLDS_US, why, sizeof why); }
static int looks(int n) { for (int i = 0; i < n; i++) if (look(1)) return i + 1; return 0; }
static void fresh(void) { memset(&G, 0, sizeof G); fine(); for (int i = 0; i < 20; i++) look(0); looks(20); }

int main(void)
{
    /* the log of 24 December 2026: longest gap, blocks too late, fewest waiting, decoded, Master Tempo, memory, looks */
    static const struct { const char *name; int gap, late, least, ahead, mt, mb, looks; } P[] = {
        { "3 decks, CDJ View", 1700, 0, 79, 754110, 1377, 212, 89 }, { "3 decks, VJ View", 1640, 0, 86, 754110, 1377, 193, 104 }, { "3 decks, FX", 1590, 0, 75, 754110, 1376, 205, 120 },
        { "3 decks, stock draws", 1800, 0, 76, 754110, 1312, 203, 87 }, { "3 decks, CDJ View again", 1580, 0, 80, 754110, 1312, 212, 87 }, { "3 decks, VJ View again", 1600, 0, 84, 754110, 1313, 192, 103 },
        { "3 decks, FX again", 1590, 0, 73, 754110, 1376, 204, 84 }, { "3 decks, song list", 1620, 0, 76, 754110, 1376, 204, 182 },
        { "4 decks, VJ View", 2140, 847, 0, 754110, 1376, 190, 89 }, { "4 decks, FX", 1860, 1123, 0, 754110, 1376, 176, 140 }, { "4 decks, song list", 1690, 1633, 0, 754110, 1376, 181, 123 } };
    for (unsigned p = 0; p < sizeof P / sizeof *P; p++) {
        fresh(); int at = 0, few = 0;
        for (int i = 0; i < P[p].looks && !at; i++) {
            D0.gap_us = (uint32_t)P[p].gap; D0.least = (uint32_t)P[p].least; D0.late = (uint32_t)(P[p].late * (i + 1) / P[p].looks - P[p].late * i / P[p].looks); g_mb = P[p].mb;
            for (int d = 0; d < 2; d++) { R[d].ahead = P[p].ahead; D0.tempo_least[d] = (uint32_t)P[p].mt; }
            if (look(1)) at = i + 1; if (G.few > few) few = G.few;
        }
        if (!P[p].late) CHECK(!at && !few, "N%u %s: not a word", p + 1, P[p].name); else CHECK(at && at <= 8, "N%u %s, %d blocks too late: stopped after %d ms, %s", p + 1, P[p].name, P[p].late, at * 250, why);
    }
    fresh(); D0.gap_us = 2950; CHECK(look(1) && !strcmp(why, "A GAP OF 2.9 ms IN THE SOUND"), "F1 one gap that is heard: %s", why);
    memset(&G, 0, sizeof G); fine(); for (int i = 0; i < 40; i++) { D0.gap_us = i == 11 ? 19000 : 1600; look(0); } D0.gap_us = 1600; looks(8); D0.gap_us = 10000;
    CHECK(look(1), "F2 a hiccup of 19 ms before the first song does not make the guard blind: a gap of 10 ms stops it");
    fresh(); D0.gap_us = 2500; D0.gaps[1] = 1; int n = looks(20); CHECK(n == DC_CLOSE, "F3 close to a gap again and again: %s", why);
    fresh(); n = 0; for (int i = 0; i < 90; i++) { D0.gaps[1] = i % 10 == 0; n |= look(1); } CHECK(!n, "F4 once in 2.5 seconds: go on");
    fresh(); n = 0; for (int i = 0; i < 100 && !n; i++) { R[0].ahead -= 11025; if (look(1)) n = R[0].ahead; } CHECK(n > 3 * XD_RATE && !strcmp(why, "DECK 1 RAN SHORT OF SOUND"), "F5 deck 1 starves: %s with %.1f s left", why, n / 44100.);
    fresh(); n = 0; R[1].ahead = 0; for (int i = 0; i < 40; i++) { n |= look(1); R[1].ahead += 40000; if (R[1].ahead > 754110) R[1].ahead = 754110; } CHECK(!n, "F6 a hot cue far away on deck 2, decoded again from nothing: go on %s", why);
    fresh(); n = 0; for (int i = 0; i < 40; i++) { int hit = i % 2 == 0; D0.tempo_least[0] = hit ? 0 : 1376; R[0].tempo = 1500; n |= look(1); } CHECK(!n, "F7 hot cues like a drum with Master Tempo on, four a second: go on %s", why);
    fresh(); D0.tempo_least[1] = 0; R[1].tempo = 60; n = looks(20); CHECK(n == 3 && !strcmp(why, "MASTER TEMPO OF DECK 2 WAS LATE"), "F8 Master Tempo of deck 2 stays short: %s after %d ms", why, n * 250);
    fresh(); n = 0; R[0].at_end = 1; for (int i = 0; i < 90; i++) { R[0].ahead -= 11025; if (R[0].ahead < 0) R[0].ahead = 0; n |= look(1); } CHECK(!n, "F9 the end of a song: go on");
    /* MEASURED, 26 December 2026: deck 2 had 2 s to go and jumped 320 beats back; 0.26 s later deck 3 was paused for it. Near its end a deck has little ahead and
     * that is no fault; after the jump it is not at its end any more, still has little ahead, and lost less than the 2 s that count as a jump */
    fresh(); n = 0; R[1].at_end = 1; for (int i = 0; i < 70; i++) { if (R[1].ahead > 2 * XD_RATE) R[1].ahead -= 11025; n |= look(1); }
    R[1].at_end = 0; R[1].ahead = XD_RATE / 2; for (int i = 0; i < 30; i++) { n |= look(1); R[1].ahead += 40000; if (R[1].ahead > 754110) R[1].ahead = 754110; }
    CHECK(!n, "F15 a jump back from the last two seconds of a song: go on %s", why);
    n = 0; for (int i = 0; i < 100 && !n; i++) { R[1].ahead -= 11025; if (look(1)) n = R[1].ahead; } CHECK(n > 3 * XD_RATE && !strcmp(why, "DECK 2 RAN SHORT OF SOUND"), "F16 and if it starves after that, it is stopped as ever: %s with %.1f s left", why, n / 44100.);
    fresh(); g_mb = 59; CHECK(look(1) && !strcmp(why, "NOT ENOUGH MEMORY"), "F10 59 MB free: %s", why);
    fresh(); D0.least = 10; looks(4); CHECK(G.few == 4 && !why[0], "F11 a second with few blocks waiting: said, not stopped (deckc.c takes Master Tempo off)"); D0.least = 70; look(1); CHECK(!G.few, "F12 and over at once");
    fresh(); D0.gap_us = 700000; D0.late = 90; D0.gaps[1] = 9; CHECK(!dc_guard(&G, 1, &D0, R, 204, 900000, why, sizeof why), "F13 the bench with its own limit: its slowness is no reason"); D0.gap_us = 1300000; CHECK(dc_guard(&G, 1, &D0, R, 204, 900000, why, sizeof why), "F14 but a gap over its limit is");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    /* the sound guard started the output again: a hole of 60 ms that is not the fault of Decks 3 and 4 */
    #define AS_RELIEF(stops, back, t) do { free_ = dc_hole(&H, stops, back, t); if (free_) D0.gap_us = D0.gaps[1] = D0.late = 0; got = look(1); } while (0)
    { struct dc_hole H; int free_, got; memset(&H, 0, sizeof H); fresh();
      AS_RELIEF(4, 900, 100000); CHECK(!free_ && !got, "H1 repairs from before it was first asked are none");
      D0.gap_us = 5000; AS_RELIEF(4, 900, 100250); CHECK(!free_ && got == 2, "H2 a gap of 5 ms and no repair: it acts"); fresh();
      AS_RELIEF(5, 900, 100500); CHECK(free_ && !got, "H3 the output was stopped, the sound is not back yet"); D0.gap_us = 60000; D0.gaps[1] = 1; D0.late = 41; AS_RELIEF(5, 100560, 100750); CHECK(free_ && !got, "H4 back after a hole of 60 ms, 41 blocks lost: Deck 3 plays on");
      fine(); D0.gap_us = 4000; g_mb = 40; AS_RELIEF(5, 100560, 101000); CHECK(free_ && got == 1 && strstr(why, "MEMORY"), "H5 memory too low in that second: it acts"); fresh();
      for (int a_ = 360000; a_ > 180000; a_ -= 60000) { R[0].ahead = a_; look(1); } R[0].ahead = 160000; AS_RELIEF(5, 100560, 101250); CHECK(free_ && got == 2 && strstr(why, "DECK 1"), "H6 and for Deck 1 short of sound"); fresh();
      D0.gap_us = 5000; AS_RELIEF(5, 100560, 101600); CHECK(!free_ && got == 2, "H7 a second after the sound is back a gap is a gap"); fresh();
      D0.gap_us = 60000; AS_RELIEF(6, 111000, 111100); CHECK(!free_ && got == 2, "H8 the next repair within 30 s: it acts"); fresh();
      AS_RELIEF(6, 111000, 111400); D0.gap_us = 60000; AS_RELIEF(7, 141000, 141100); CHECK(free_ && !got, "H9 one after 30 s is forgiven again"); fresh();
      D0.gap_us = 60000; AS_RELIEF(8, 141600, 141700); CHECK(!free_ && got == 2, "H10 another one in the same second is not"); fresh();
      D0.gap_us = 5000; AS_RELIEF(9, 180000, 190000); CHECK(!free_ && got == 2, "H11 one that nobody looked at, ten seconds ago: nothing is forgiven for it"); fresh();
      int n_ = 0; for (uint32_t t = 200000; t < 220000; t += 250) n_ += dc_hole(&H, 10, 180000, t); CHECK(n_ == 20, "H12 the sound does not come back: five seconds, no more"); }
    return fails != 0;
}
