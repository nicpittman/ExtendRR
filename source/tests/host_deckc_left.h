/* host_deckc_left.h -- ExtendRR: the left side's fader, knobs and CUE button while the hands are on deck 3, for tests/host_deckc_test.c:
 * what the key does and what the screen says (dc_core.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int left_says(int why, int n, const char *t) { dc_say_why(&H, &I, why, n); return SAYS(t); }
static void left_strip(void)
{
    /* CUE of channel 1 */
    at_three(DC_X_PLAYS); I.strip = 1; int n = g_n[DC_C_PHONES]; CHECK(dc_press(&H, &I, DC_K_HPCUE, 0, 0) && !dc_press(&H, &I, DC_K_HPCUE, 1, 0), "LS1 CUE 1 with the hands on deck 3 is kept, CUE 2 never"); xstep(); CHECK(g_n[DC_C_PHONES] == n + 1, "LS1 and it is deck 3's headphones");
    I.strip = 0; CHECK(!dc_press(&H, &I, DC_K_HPCUE, 0, 0), "LS2 where the channel could not be lent, CUE 1 stays deck 1's");
    at_three(DC_X_NONE); I.strip = 1; n = g_n[DC_C_PHONES]; CHECK(dc_press(&H, &I, DC_K_HPCUE, 0, 0) && SAYS("NO SONG ON DECK 3: SHIFT + LOAD"), "LS2 no song: it says how one comes"); xstep(); CHECK(g_n[DC_C_PHONES] == n, "LS2 and does nothing");
    at_three(DC_X_PLAYS); I.strip = 1; dc_press(&H, &I, DC_K_VINYL, 0, 0); CHECK(H.side < 0 && !dc_press(&H, &I, DC_K_HPCUE, 0, 0), "LS3 the hands on deck 1 again: CUE 1 is the player's");
    /* what it says when a hand is on one of them */
    at_three(DC_X_PLAYS); I.one = I.strip = 1; I.fval = 0; CHECK(left_says(DC_W_ST, 4 | DC_ST_WAITS, "FIRST: FADER 1 ALL THE WAY DOWN"), "LS4 the first time");
    /* deck 1 plays and the room hears it, deck 3 stands: who pulls FADER 1 means deck 1. So it says who plays, and the key back */
    deck(0, 1, 1, 256, 7); I.x = DC_X_STANDS; CHECK(left_says(DC_W_ST, 4 | DC_ST_WAITS, "DECK 1 PLAYS ON. VINYL: BACK TO DECK 1"), "LS4 the room hears deck 1, deck 3 stands");
    I.d[0].level = 0; CHECK(left_says(DC_W_ST, 4 | DC_ST_WAITS, "FIRST: FADER 1 ALL THE WAY DOWN"), "LS4 deck 1 plays unheard"); deck(0, 1, 0, 256, 7); CHECK(left_says(DC_W_ST, 4 | DC_ST_WAITS, "FIRST: FADER 1 ALL THE WAY DOWN"), "LS4 deck 1 stands");
    deck(0, 1, 1, 256, 7); I.x = DC_X_PLAYS; CHECK(left_says(DC_W_ST, 4 | DC_ST_WAITS, "FIRST: FADER 1 ALL THE WAY DOWN"), "LS4 deck 3 plays: then its way into the room");
    I.fval = 700; CHECK(left_says(DC_W_ST, 4 | DC_ST_WAITS | DC_ST_UP, "FADER 1: FIRST UP TO WHERE DECK 3 HAS IT") && left_says(DC_W_ST, 4 | DC_ST_WAITS, "FADER 1: FIRST DOWN TO WHERE DECK 3 HAS IT"), "LS4 later: the way to its place");
    I.low = I.mid = I.high = I.trim = 0; CHECK(left_says(DC_W_ST, 3 | DC_ST_WAITS, "LOW 1: FIRST LEFT TO THE MIDDLE") && left_says(DC_W_ST, 0 | DC_ST_WAITS | DC_ST_UP, "TRIM 1: FIRST RIGHT TO THE MIDDLE"), "LS5 knobs that wait for the middle");
    I.low = -100; I.mid = -40; I.high = 0; I.trim = 20; CHECK(left_says(DC_W_ST, 3, "DECK 3: BASS OFF") && left_says(DC_W_ST, 2, "DECK 3: MIDS 60 %") && left_says(DC_W_ST, 1, "DECK 3: HIGHS AS IN THE SONG") && left_says(DC_W_ST, 0, "DECK 3: TRIM 120 %"), "LS5 knobs that work: what deck 3 has now");
    CHECK(left_says(DC_W_ST1, 4 | DC_ST_UP, "FADER 1: FIRST UP TO WHERE DECK 1 HAS IT") && left_says(DC_W_ST1, 2, "MID 1: FIRST LEFT TO WHERE DECK 1 HAS IT"), "LS6 back on deck 1: whose place it waits for");
    CHECK(left_says(DC_W_ST_PHONES, 0, "HEADPHONES ONLY FOR NOW"), "LS6 FADER 1 while it is in the headphones only");
    /* the hand-over: fader 1 has work already */
    at_three(DC_X_PLAYS); I.d[0].plays = I.d[1].plays = 0; I.d[0].level = I.d[1].level = 0; I.one = 0; n = dc_give_to(&I); I.one = 1; CHECK(n == 0 && dc_give_to(&I) == 1, "LS7 both decks could take the song: with deck 3 on FADER 1 it is deck 2, whose fader is only pushed up");
    I.d[1].plays = 1; I.d[1].level = 256; CHECK(dc_give_to(&I) == 0, "LS7 only deck 1 can: deck 1"); I.give = GV_THERE; I.give_to = 0; I.first_down = 1; H.why = 0; CHECK(SAYS("FADER 1 DOWN, THEN UP: DECK 1 TAKES OVER"), "LS7 and it says that FADER 1 has to be down first");
    I.first_down = 0; I.give = GV_OFF; I.d[0].plays = I.d[1].plays = 0; I.d[0].level = I.d[1].level = 0; I.lent = 3; CHECK(dc_give_to(&I) == 0, "LS7 decks 3 and 4 have both faders: then the deck of its own side"); I.lent = 2; CHECK(left_says(DC_W_G_FADER, 2, "FIRST: VINYL, THEN FADER 2 ALL THE WAY DOWN") && left_says(DC_W_G_FADER, 1, "FIRST: FADER 1 ALL THE WAY DOWN"), "LS7 a fader that is lent has to be given back first"); I.lent = 0;
    /* deck 4 says it all of its own side, and the names of buttons with two numbers stay */
    I.n = 1; I.fval = 700; CHECK(left_says(DC_W_ST, 4 | DC_ST_WAITS | DC_ST_UP, "FADER 2: FIRST UP TO WHERE DECK 4 HAS IT") && left_says(DC_W_ST1, 4 | DC_ST_UP, "FADER 2: FIRST UP TO WHERE DECK 2 HAS IT") && left_says(DC_W_ST1, 3, "LOW 2: FIRST LEFT TO WHERE DECK 2 HAS IT"), "LS8 deck 4: FADER 2, LOW 2, and deck 2 beside it");
    I.trim = 0; CHECK(left_says(DC_W_ST, 0 | DC_ST_WAITS | DC_ST_UP, "TRIM 2: FIRST RIGHT TO THE MIDDLE") && left_says(DC_W_ST_PHONES, 0, "HEADPHONES ONLY FOR NOW"), "LS8 TRIM 2; DECK 1/2 is a button and keeps its name");
    H.why = 0; I.x = DC_X_PLAYS; I.own = 1; I.pct = 0; I.xf = DC_XF_LOCKED; I.mode = DC_MIX; H.side = 1; CHECK(SAYS("FIRST: FADER 2 ALL THE WAY DOWN"), "LS8 the first time"); H.side = -1; CHECK(SAYS("VINYL, THEN FADER 2: THE ROOM HEARS IT"), "LS8 with the hands on deck 2"); I.n = 0; I.own = 0;
}
