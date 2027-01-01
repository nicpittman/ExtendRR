/* host_deckc_cross.h -- ExtendRR: deck C on the crossfader (dc_cross.c and dc_core.c), for tests/host_deckc_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The crossfader does nothing until it was at its silent end; no way leads around that. Then the tempo slider, which stays the
 * real deck's while deck C follows.
 */
static struct dc_cross X; static int g_where, g_thru; static float g_vol;
static void xstep(void)                             /* 10 ms, as deckc.c's step() does it */
{
    int loads = g_n[DC_C_LOAD];
    I.own = 1; I.xf = (uint8_t)dc_cross_step(&X, g_where, g_thru, I.right, &g_vol);
    I.pct = (uint8_t)(g_vol > 0 && g_vol < 0.01f ? 1 : g_vol * 100.f + 0.5f);
    step();
    if (g_n[DC_C_LOAD] != loads) { dc_cross_close(&X); I.pct = 0; g_vol = 0; }
}
static void xrun(int ms) { for (; ms > 0; ms -= 10) xstep(); }
static void xgo(int to) { while (g_where != to) { int by = to - g_where; g_where += by > 40 ? 40 : by < -40 ? -40 : by; xstep(); } }
static void xworld(int where) { world(DC_MIX); memset(&X, 0, sizeof X); g_where = where; g_thru = 1; deck(0, 1, 1, 256, 7); deck(1, 1, 1, 256, 8); xrun(100); }

static void crossfader(void)
{
    int leaks = 0;
    for (int at = 0; at <= 1000; at++) for (int v = 0; v < 4; v++) {
        xworld(at); g_thru = v >> 1; I.right = v & 1; xrun(50); dc_press(&H, &I, DC_K_LOAD, 1, 1); xstep(); I.x = DC_X_STANDS; xrun(100); dc_press(&H, &I, DC_K_PLAY, DC_SIDE, 0);
        for (int n = 0; n < 100; n++) { xstep(); leaks += g_vol > 0; }
    }
    CHECK(!leaks, "X0 wherever the crossfader stands when it is switched on, loaded and played: not touched, not heard in the room");
    /* The test player: it rests between 330 and 684 of 1023 */
    static const int REST[] = { 323, 400, 455, 512, 560, 600, 669 }; int ok = 1;
    for (int r = 0; r < 2; r++) for (unsigned i = 0; i < sizeof REST / sizeof *REST; i++) {
        xworld(REST[i]); I.right = (uint8_t)r; dc_press(&H, &I, DC_K_LOAD, 1, 1); xstep(); I.x = DC_X_STANDS; xrun(3000); dc_press(&H, &I, DC_K_PLAY, DC_SIDE, 0); xrun(5000); ok &= I.x == DC_X_PLAYS && g_vol == 0;
        xgo(REST[i] + 60); xgo(REST[i] - 60); xrun(1000); ok &= g_vol == 0 && I.xf == DC_XF_LOCKED && !strcmp(say(), r ? "FIRST: CROSSFADER ALL THE WAY RIGHT" : "FIRST: CROSSFADER ALL THE WAY LEFT");
    }
    CHECK(ok, "X1 the crossfader rests in the middle, or is brushed: deck C plays and the room hears nothing. It says where to go first");
    xworld(500); dc_press(&H, &I, DC_K_LOAD, 1, 1); xstep(); I.x = DC_X_STANDS; xrun(2600); CHECK(H.side == DC_SIDE && g_ask == -1, "X2 SHIFT + LOAD 2 with both decks busy: the left side works it, no place is asked for");
    dc_press(&H, &I, DC_K_PLAY, DC_SIDE, 0); xrun(100); xgo(0); CHECK(g_vol == 0 && I.xf == DC_XF_OPEN && SAYS("CROSSFADER RIGHT: THE ROOM HEARS IT"), "X2 at the silent end once: now it works");
    float was = 0, most = 0; ok = 1; for (int w = 0; w <= 1000; w++) { g_where = w; xstep(); if (g_vol < was) ok = 0; if (g_vol - was > most) most = g_vol - was; was = g_vol; } CHECK(ok && was == 1 && most < 0.002f, "X3 it opens evenly, from nothing to as loud as a deck");
    CHECK(I.pct == 100 && SAYS("THE ROOM HEARS DECK 3: 100 %"), "X3 and says how far"); { struct dc_words w; struct dc_more m = { 0 }; dc_words(&H, &I, &m, &w); CHECK(w.phones && w.air == DC_AIR_XF, "X3 open to the end: the headphones keep it, as a channel with CUE on"); } xgo(800);
    CHECK(dc_press(&H, &I, DC_K_LOAD, 0, 1) && SAYS("THE ROOM HEARS IT: FADE IT OUT FIRST"), "X4 another song while the room hears it: refused"); xgo(0); CHECK(g_n[DC_C_LOAD] == 1 && I.x == DC_X_PLAYS && g_vol == 0, "X4 back at the silent end: it is out, and runs on");
    xgo(600); I.x = DC_X_STANDS; xrun(3000); CHECK(SAYS("CROSSFADER IS OPEN: THE ROOM HEARS PLAY") && dc_press(&H, &I, DC_K_LOAD, 1, 1), "X5 it stands with the crossfader open: said, and a new song may come"); xstep(); I.x = DC_X_STANDS; xrun(50); dc_press(&H, &I, DC_K_PLAY, DC_SIDE, 0); xrun(4000);
    CHECK(I.x == DC_X_PLAYS && g_vol == 0 && I.xf == DC_XF_LOCKED, "X5 the new song: silent again until the end was touched"); xgo(900); CHECK(g_vol == 0, "X5 whichever way it goes"); xgo(0); xgo(500); CHECK(g_vol > 0.4f && g_vol < 0.5f, "X5 then it works again");
    g_thru = 0; xstep(); CHECK(g_vol == 0 && SAYS("TO MIX: CROSSFADER CURVE TO THRU"), "X6 the switch leaves THRU: the crossfader is decks 1 and 2's at once, deck C is out"); g_thru = 1; xrun(500); CHECK(g_vol == 0 && I.xf == DC_XF_LOCKED, "X6 back at THRU: not by itself, from the silent end");
    xgo(0); xgo(300); g_where = -1; xstep(); CHECK(g_vol == 0, "X6 the place cannot be read: out");
    xworld(0); dc_press(&H, &I, DC_K_LOAD, 1, 1); xstep(); I.x = DC_X_PLAYS; xrun(500); g_where = 540; xrun(500); CHECK(g_vol == 0 && I.xf == DC_XF_LOCKED, "X7 the player says 0 until it is moved for the first time, and it was in the middle: that leap opens nothing"); xgo(0); xgo(540); CHECK(g_vol > 0.4f, "X7 after the silent end it does");
    xworld(500); dc_press(&H, &I, DC_K_LOAD, 1, 1); xstep(); I.x = DC_X_PLAYS; xrun(50); xgo(0); g_where = 1000; xstep(); CHECK(g_vol == 1, "X7 later a fast hand may do that"); g_where = 0; xstep(); CHECK(g_vol == 0, "X7 and a shove to the silent end takes it out at once");
    CHECK(!dc_press(&H, &I, DC_K_LOAD, 1, 0) && !dc_press(&H, &I, DC_K_LOAD, 0, 0) && H.side == DC_SIDE, "X8 LOAD without SHIFT: the player's; the left side stays deck 3's until that song is there");
    I.held = 1; g_where = 700; xrun(100); CHECK(SAYS("TOO LOUD TOGETHER: DECK 3 IS TURNED DOWN"), "X9 three songs are too loud together: it says who is turned down");
    xworld(500); I.right = 1; dc_press(&H, &I, DC_K_LOAD, 1, 1); xstep(); I.x = DC_X_PLAYS; xgo(0); CHECK(g_vol == 0, "X10 silent end RIGHT: the left end opens nothing"); xgo(1000); xgo(250); CHECK(g_vol > 0.6f && I.pct > 60, "X10 from the right end on it does");
    /* random hands */
    unsigned opened = 0, loud = 0, ends = 0; ok = 1; xworld(500); int touched = 0;
    for (int n = 0; n < 200000; n++) {
        int loads = g_n[DC_C_LOAD], d = rnd() % 2;
        if (rnd() % 50 == 0) I.hand = (uint8_t)(rnd() % 2);
        if (rnd() % 9 == 0) dc_deck_up(&H, &I);
        switch (rnd() % 12) {
        case 0: g_where = rnd() % 1001; break; case 1: g_where = rnd() % 3 ? g_where : 1000 * (rnd() % 2); break; case 2: if (rnd() % 20 == 0) g_thru = !g_thru; break; case 3: if (rnd() % 200 == 0) { I.right = !I.right; touched = 0; } break;
        case 4: if (I.x == DC_X_LOADS) I.x = DC_X_STANDS; break; case 5: I.d[d].plays = !I.d[d].plays; break; case 6: I.d[d].level = (rnd() % 3) * 128; break;
        default: dc_press(&H, &I, (int)(rnd() % 9), d, rnd() % 3 == 0);
        }
        if (!g_thru) touched = 0; else if ((I.right ? 1000 - g_where : g_where) <= DC_XF_END) { touched = 1; ends++; }
        xstep();
        if (g_n[DC_C_LOAD] != loads) touched = 0;
        if (g_vol > 0) { opened++; if (!touched) loud++; }
        if (g_ask != -1 || I.seat != -1) ok = 0;
    }
    if (!ok || loud) printf("     %u of %u open looks without the silent end before; places asked for: %d\n", loud, opened, !ok);
    CHECK(ok && !loud && opened > 5000 && ends > 1000, "X11 200000 random hands: never open without the silent end since the last song or the last THRU, and never a place in the mixer asked for");
}
/* Its headphones CUE: SHIFT + MASTER TEMPO and SHIFT + TEMPO RANGE of its side, while the hands are on it. Nothing else changes it */
static void own_cue(void)
{
    struct dc_words w; struct dc_more m = { .mixing_at_master = 1 }; int n, ok = 1;
    xworld(500); dc_press(&H, &I, DC_K_LOAD, 1, 1); xstep(); I.x = DC_X_STANDS; xrun(100); n = g_n[DC_C_PHONES];
    CHECK(I.cue && dc_press(&H, &I, DC_K_MT, 0, 1) && (xstep(), !I.cue) && !g_n[DC_C_MT], "Q1 SHIFT + MASTER TEMPO: its CUE is off, Master Tempo stays as it is");
    CHECK(dc_press(&H, &I, DC_K_RANGE, 0, 1) && (xstep(), I.cue) && g_n[DC_C_PHONES] == n + 2, "Q1 SHIFT + TEMPO RANGE does the same: on");
    dc_press(&H, &I, DC_K_MT, 0, 0); xstep(); CHECK(g_n[DC_C_MT] == 1 && I.cue && dc_press(&H, &I, DC_K_RANGE, 0, 0) && SAYS("NOT ON DECK 3 YET"), "Q2 without SHIFT they are what they were");
    CHECK(!dc_press(&H, &I, DC_K_MT, 1, 1) && !dc_press(&H, &I, DC_K_RANGE, 1, 1), "Q2 the right side's are the player's"); dc_press(&H, &I, DC_K_VINYL, 0, 0); CHECK(!dc_press(&H, &I, DC_K_MT, 0, 1) && !dc_press(&H, &I, DC_K_RANGE, 0, 1), "Q2 with the hands on deck 1 the left side's too"); dc_press(&H, &I, DC_K_VINYL, 0, 0); xstep(); CHECK(I.cue && g_n[DC_C_PHONES] == n + 2, "Q2 and nothing changed");
    dc_press(&H, &I, DC_K_PLAY, DC_SIDE, 0); xrun(3000); for (int v = 0; v < 2; v++) { ok = 1; for (int at = 0; at <= 1000; at += 5) { g_where = at; xstep(); dc_words(&H, &I, &m, &w); ok &= w.phones == !v; } CHECK(ok && w.air, v ? "Q3 off: nowhere on its way" : "Q3 on: in the headphones over the whole way of the crossfader, also at 100 %"); if (!v) { dc_press(&H, &I, DC_K_MT, 0, 1); xstep(); } }
    xgo(0); xrun(3000); I.strip = 1; dc_words(&H, &I, &m, &w); CHECK(!w.phones && !w.air && !w.warn && !strstr(w.say, "NOBODY"), "Q4 off, and the crossfader is closed: no lecture, for its headphones sign is grey"); m.listens = 1; dc_words(&H, &I, &m, &w); CHECK(!strcmp(w.say, "NOBODY HEARS IT. PRESS CUE 1 FOR HEADPHONES"), "Q4 but right after PLAY or CUE it says what helps"); m.listens = 0; I.strip = 0;
    dc_press(&H, &I, DC_K_LOAD, 1, 1); xstep(); CHECK(I.cue, "Q5 the next song: on again"); I.x = DC_X_NONE; CHECK(dc_press(&H, &I, DC_K_MT, 0, 1) && SAYS("NO SONG ON DECK 3: SHIFT + LOAD"), "Q5 no song: it says so");
}
static void deck_key(void)                          /* DECK 1/2: 1, 2, 3, back to 1. Between 1 and 2 the player's own key does it */
{
    #define TAP() (I.ms += 10, took = dc_press(&H, &I, DC_K_DECK, 0, 0), took ? 0 : (I.act = (int8_t)!I.act, 0), I.ms += 100, dc_deck_up(&H, &I), dc_deck_of(&H, &I))
    int took; xworld(0); I.act = 0;
    CHECK(!dc_press(&H, &I, DC_K_DECK, 0, 0) && H.side == -1, "W1 the setting is off: DECK 1/2 is the player's"); dc_deck_up(&H, &I); CHECK(H.side == -1 && !H.tap_at, "W1 and letting go too");
    I.hand = DC_H_TAP; CHECK(!dc_press(&H, &I, DC_K_DECK, 0, 1) && H.side == -1 && !H.tap_at, "W1 SHIFT + DECK 1/2 is stock, always"); dc_deck_up(&H, &I);
    int ok = 1; for (int k = 0; k < 4; k++) { ok &= TAP() == 2 && !took; ok &= TAP() == 3 && took && I.act == 1; ok &= TAP() == 1 && !took; } CHECK(ok, "W2 tap by tap: 2, 3, 1, four times round. The player's own key goes from 1 to 2 and from 2 to 1, and never sees the tap to 3");
    CHECK(H.tap_at && I.ms - H.tap_at <= 100, "W2 every tap shows the boxes, also those of the player");
    I.d[1].loaded = 0; I.act = 0; ok = TAP() == 3 && took; ok &= TAP() == 1 && took; CHECK(ok, "W3 no song on deck 2, where the player's key does not go: 1, 3, 1, never stuck"); I.d[1].loaded = 1;
    I.act = 1; I.d[0].loaded = 0; ok = TAP() == 3; ok &= TAP() == 2 && took; I.d[0].loaded = 1; xrun(30); CHECK(ok, "W3 no song on deck 1: 2, 3, 2");
    I.act = -1; ok = dc_press(&H, &I, DC_K_DECK, 0, 0); dc_deck_up(&H, &I); ok &= H.side == 0 && dc_press(&H, &I, DC_K_DECK, 0, 0); dc_deck_up(&H, &I); ok &= H.side == -1 && !dc_deck_of(&H, &I); CHECK(ok, "W3 the player's place is not known: deck 3 and back, and no box is lit for a guess"); I.act = 1;
    CHECK(I.x == DC_X_NONE && TAP() == 3 && dc_press(&H, &I, DC_K_PLAY, 0, 0) && SAYS("NO SONG ON DECK 3: SHIFT + LOAD"), "W4 it goes to deck 3 without a song too, and says how one comes");
    I.x = DC_X_PLAYS; xgo(700); xrun(2500); TAP(); TAP(); CHECK(TAP() == 3, "W5 round again"); int n = g_n[DC_C_PLAY];
    CHECK(dc_press(&H, &I, DC_K_PLAY, 0, 0) && !SAYS("THE ROOM HEARS DECK 3: NOT STOPPED"), "W5 PLAY right after that is deck 3's"); xstep(); CHECK(I.x == DC_X_STANDS && g_n[DC_C_PLAY] == n + 1, "W5 and it works at once, as on the player, also while the room hears it");
    I.x = DC_X_PLAYS; CHECK(TAP() == 1 && !dc_press(&H, &I, DC_K_PLAY, 0, 0) && !dc_press(&H, &I, DC_K_CUE, 0, 0) && !dc_press(&H, &I, DC_K_PLAY, 1, 0), "W6 back to deck 1, which the room hears: its PLAY and CUE are the player's from the first press (18i: nothing for two seconds)");
    /* held: the mixer, once. The hands stay where they were, from each of the three, also where the player got the press */
    static const struct { int8_t side, act; } P[] = { { -1, 0 }, { -1, 1 }, { 0, 1 }, { 0, 0 } }; int held = 1;
    for (int k = 0; k < 4; k++) for (int hand = 0; hand < 2; hand++) {
        H.side = P[k].side; I.act = P[k].act; I.hand = hand ? DC_H_TAP : DC_H_OFF; H.tap_at = 0; int n0 = g_n[DC_C_MIXER]; took = dc_press(&H, &I, DC_K_DECK, 0, 0); if (!took) I.act = (int8_t)!I.act;
        xrun(480); ok = g_n[DC_C_MIXER] == n0; xrun(2000); ok &= g_n[DC_C_MIXER] == n0 + 1; dc_deck_up(&H, &I); xrun(100); ok &= g_n[DC_C_MIXER] == n0 + 1 && H.side == P[k].side && !H.tap_at && (hand || !took); if (!ok) printf("     case %d, %d\n", k, hand); held &= ok;
    }
    CHECK(held, "W7 held for half a second on 1, 2 or 3, the key ours or stock: the mixer once, and the hands stay where they were");
    I.hand = DC_H_TAP; H.side = 0; H.tap_at = 0; dc_press(&H, &I, DC_K_BACK, 0, 1); CHECK(H.side == -1 && H.tap_at == I.ms, "W7 the hands go back, and the large sign says whose the left side is now");
    #undef TAP
}
static void slider_stays(void)
{
    world(DC_PHONES); deck(1, 1, 1, 256, 7); deck(0, 1, 0, 0, 8); I.master = 1; run(20); dc_slider(&H, &I, 0, 100); dc_press(&H, &I, DC_K_LOAD, 1, 1); step(); CHECK(dc_slider(&H, &I, 0, 150) && SAYS("THE SONG IS STILL LOADING") && !dc_slider(&H, &I, 1, 100), "V1 the left slider is deck 3's from the first moment; the right one is deck 2's");
    I.x = DC_X_STANDS; I.follow = DC_FW_WILL; CHECK(dc_slider(&H, &I, 0, 300) && SAYS("DECK 3 TAKES THE TEMPO OF MASTER (2)"), "V2 before PLAY it says whose tempo comes"); step();
    I.x = DC_X_PLAYS; I.follow = DC_FW_IN; dc_press(&H, &I, DC_K_VINYL, 0, 0); dc_press(&H, &I, DC_K_VINYL, 0, 0); int ok = 1; for (int v = 300; v < 319; v++) ok &= dc_slider(&H, &I, 0, v); step(); CHECK(ok && !g_n[DC_C_TEMPO], "V2 in sync: a brush of the slider does nothing");
    CHECK(dc_slider(&H, &I, 0, 330) && SAYS("SYNC OFF: THE TEMPO IS YOURS"), "V3 a real move is the DJ's: deck 3 has its own tempo, and it says so"); step(); I.follow = DC_FW_FREE; CHECK(g_n[DC_C_TEMPO] == 1 && g_v[DC_C_TEMPO] == 12, "V3 by as much as the hand went, no leap"); CHECK(dc_slider(&H, &I, 0, 331), "V3 from then on every step"); step(); CHECK(g_v[DC_C_TEMPO] == 1, "V3 of it counts");
    I.follow = DC_FW_IN; dc_press(&H, &I, DC_K_VINYL, 0, 0); CHECK(dc_slider(&H, &I, 0, 200) && SAYS("DECK 1: MOVE TEMPO BACK TO ITS LAST VALUE") && !dc_slider(&H, &I, 0, 95) && !dc_slider(&H, &I, 0, 400), "V4 back on deck 1: its slider picks it up where it was before all that, without a leap, then it is free");
}
