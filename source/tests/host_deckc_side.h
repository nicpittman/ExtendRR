/* host_deckc_side.h -- ExtendRR: deck 3 is one whole side of the unit or none of it (dc_core.c), for tests/host_deckc_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * LOAD with and without SHIFT and the player's LOAD LOCK, DECK 1/2 through all decks, and every other key of that side.
 */
static void at_three(int x)                         /* deck 1 plays, 2 stands, a song on deck 3 and the hands there */
{
    xworld(500); I.d[1].plays = 0; xrun(50); dc_press(&H, &I, DC_K_LOAD, 0, 1); xstep(); I.x = (uint8_t)x; xrun(3000);
}
static void load_keys(void)
{
    /* LOAD without SHIFT is the player's: that side is its own deck again, but only when the song is really there */
    at_three(DC_X_PLAYS); CHECK(!dc_press(&H, &I, DC_K_LOAD, 0, 0) && H.side == 0, "L1 LOAD 1 goes to the player; until the song is there the left side stays deck 3");
    xrun(5000); CHECK(H.side == 0, "L1 the player did not take it (LOAD LOCK, a file it cannot play): the left side is still deck 3");
    dc_press(&H, &I, DC_K_LOAD, 0, 0); I.d[0].loaded = I.d[0].plays = 0; xrun(400); int waits = H.side == 0; I.d[0].loaded = 1; I.d[0].song = 9; xrun(30); CHECK(waits && H.side == -1, "L2 the new song is on deck 1: now its buttons are deck 1's");
    at_three(DC_X_PLAYS); I.d[0].loaded = 0; xrun(400); I.d[0].loaded = 1; xrun(30); CHECK(H.side == -1, "L2 also the same song once more, and from any list");
    at_three(DC_X_PLAYS); I.d[1].loaded = 0; xrun(100); I.d[1].loaded = 1; I.d[1].song = 12; xrun(100); CHECK(H.side == 0, "L3 a song for deck 2 changes nothing on the left side");
}
/* the same song came to two decks without being asked for (note 151): one hold too long was enough. Now the thread is asked whether it could be done, and only a second hold does it */
static void hold_sync(int ms) { dc_press(&H, &I, DC_K_SYNC, 0, 0); xrun(ms); dc_sync_up(&H); xstep(); }
static void asks(int d) { H.give_deck = (int8_t)d; H.give_until = I.ms + DC_ASK_MS; dc_say_why(&H, &I, DC_W_G_ASK, d + 1); xstep(); }            /* what deckc.c does with DC_C_GIVE_ASK when that deck can take it */
static void asked_twice(void)
{
    int n = g_n[DC_C_GIVE_ASK], t = g_n[DC_C_SYNC];
    hold_sync(3000); CHECK(g_n[DC_C_GIVE_ASK] == n + 1 && g_v[DC_C_GIVE_ASK] == 1 && !g_n[DC_C_GIVE], "L6 held for three seconds: it asks once, and nothing else"); asks(1);
    xrun(4500); CHECK(SAYS("HOLD SYNC AGAIN: THIS SONG TO DECK 2"), "L6 the question stays for as long as it can be answered"); xrun(600); CHECK(!SAYS("HOLD SYNC AGAIN: THIS SONG TO DECK 2"), "L6 and then goes");
    hold_sync(800); CHECK(!g_n[DC_C_GIVE] && g_n[DC_C_GIVE_ASK] == n + 2, "L6 held again, but too late: it asks once more"); asks(1);
    hold_sync(150); CHECK(g_n[DC_C_SYNC] == t + 1, "L6 a tap meanwhile is SYNC"); hold_sync(800); CHECK(!g_n[DC_C_GIVE], "L6 and no answer: the next hold asks again"); asks(1);
    dc_press(&H, &I, DC_K_PLAY, 0, 0); xrun(100); hold_sync(800); CHECK(!g_n[DC_C_GIVE], "L6 another key in between: the question is over"); asks(1);
    I.d[0].plays = 0; I.d[0].level = 0; hold_sync(800); CHECK(!g_n[DC_C_GIVE] && g_v[DC_C_GIVE_ASK] == 0, "L6 it would be another deck now: that one is asked about first"); asks(0); I.d[0].plays = 1; I.d[0].level = 256; hold_sync(800); asks(1);
    hold_sync(800); CHECK(g_n[DC_C_GIVE] == 1 && g_v[DC_C_GIVE] == 1, "L6 held a second time in time: deck 2, which stands with its fader down, though the hands are on the left side");
    n = g_n[DC_C_GIVE_ASK]; hold_sync(800); CHECK(g_n[DC_C_GIVE] == 1 && g_n[DC_C_GIVE_ASK] == n + 1, "L6 one question, one answer"); I.give = 1; hold_sync(800); CHECK(g_n[DC_C_GIVE] == 2, "L6 while it is on its way one hold calls it off"); I.give = 0; xrun(3000); g_n[DC_C_GIVE] = 0;
}
static void lock_and_keys(void)
{
    /* LOAD LOCK: the player does not load over a deck that plays, and so does deck 3 */
    at_three(DC_X_PLAYS); I.lock = 1; int n = g_n[DC_C_LOAD]; CHECK(dc_press(&H, &I, DC_K_LOAD, 0, 1) && SAYS("DECK 3 PLAYS: LOAD LOCK IS ON"), "L4 LOAD LOCK on, deck 3 plays in the headphones: SHIFT + LOAD is refused and says why"); xstep(); CHECK(g_n[DC_C_LOAD] == n && I.x == DC_X_PLAYS && H.side == 0, "L4 nothing was loaded, it plays on");
    I.x = DC_X_STANDS; CHECK(dc_press(&H, &I, DC_K_LOAD, 1, 1), "L4 it stands:"); xstep(); CHECK(g_n[DC_C_LOAD] == n + 1, "L4 the song comes"); I.x = DC_X_PLAYS; I.lock = 0; dc_press(&H, &I, DC_K_LOAD, 1, 1); xstep(); CHECK(g_n[DC_C_LOAD] == n + 2, "L4 LOAD LOCK off: also while it plays unheard, as a deck does");
    /* every key of the left side, with and without SHIFT, whatever is on deck 3: the player gets none but LOAD */
    int got = 0, right = 0, vinyl = 0, all = 0;
    for (int x = DC_X_NONE; x <= DC_X_PLAYS; x++) for (int key = DC_K_PLAY; key < DC_K_PAD + 4; key++) for (int sh = 0; sh < 2; sh++) {
        if (key == DC_K_DECK || key == DC_K_BACK) continue;           /* no keys of one side */
        if (key == DC_K_VINYL && sh) { vinyl += !dc_press(&H, &I, key, 0, sh); H.n = 0; all++; continue; }       /* deck 3 goes by the player's VINYL: that key is the player's */
        at_three(x); I.strip = 1; got += !dc_press(&H, &I, key, 0, sh); right += dc_press(&H, &I, key, 1, sh) != 0; H.n = 0;
    }
    CHECK(!got && !right, "L5 with the hands on deck 3 no key of the left side gets to deck 1, and none of the right side is taken"); CHECK(all && vinyl == all, "L5 but SHIFT + VINYL, always: the player's setting is deck 3's as well");
    /* SYNC: a tap is the MASTER's tempo and beat, held it is the hand-over, to the deck that can take it */
    at_three(DC_X_PLAYS); n = g_n[DC_C_SYNC]; dc_press(&H, &I, DC_K_SYNC, 0, 0); xrun(150); dc_sync_up(&H); xstep(); CHECK(g_n[DC_C_SYNC] == n + 1 && !g_n[DC_C_GIVE] && strncmp(say(), "HOLD", 4), "L6 SYNC tapped: in sync with the MASTER, and not a word of the other use");
    dc_press(&H, &I, DC_K_SYNC, 0, 0); xrun(400); I.d[1].level = 0; CHECK(SAYS("HOLD SYNC: THIS SONG TO DECK 2?"), "L6 held a little longer: it says what holding does"); xrun(400); CHECK(!g_n[DC_C_GIVE], "L6 held once: no deck gets the song, however long it is held"); dc_sync_up(&H); xstep(); CHECK(g_n[DC_C_SYNC] == n + 1, "L6 and letting go is no tap");
    asked_twice();
    I.d[0].plays = 0; I.d[0].level = 0; CHECK(dc_give_to(&I) == 0, "L7 both could take it: the left one"); I.d[1].plays = 1; CHECK(dc_give_to(&I) == 0, "L7 only deck 1"); I.d[0].plays = 1; I.d[0].level = 200; I.d[1].level = 100; CHECK(dc_give_to(&I) == 1, "L7 neither: the one that is nearer to it, to say what is missing");
}
/* HOLD SHIFT + LOAD: the song is taken off deck 3 */
static void takes_off(void)
{
    int n;
    #define HELD(t) (dc_load_down(&H, &I), xrun(t), H.load_at = 0)
    at_three(DC_X_STANDS); n = g_n[DC_C_EJECT]; HELD(200); CHECK(g_n[DC_C_EJECT] == n && !H.why, "U1 SHIFT + LOAD tapped: nothing goes, and not a word of it");
    dc_load_down(&H, &I); xrun(400); int hint = SAYS("HOLD SHIFT + LOAD: EMPTY DECK 3"); H.load_at = 0; xrun(900); CHECK(hint && g_n[DC_C_EJECT] == n, "U1 held a little longer it says what holding does; let go in time nothing goes");
    HELD(800); CHECK(g_n[DC_C_EJECT] == n + 1 && H.side < 0 && SAYS("DECK 3 IS EMPTY NOW"), "U2 held: the song is off, the left side is deck 1's again, and it says so");
    at_three(DC_X_PLAYS); n = g_n[DC_C_EJECT]; HELD(800); CHECK(g_n[DC_C_EJECT] == n + 1, "U3 it plays, only in the headphones: also at once");
    at_three(DC_X_PLAYS); I.lock = 1; n = g_n[DC_C_EJECT]; HELD(800); CHECK(g_n[DC_C_EJECT] == n && H.side == 0 && SAYS("LOAD LOCK IS ON. HOLD AGAIN: EMPTY"), "U4 with LOAD LOCK it asks"); HELD(800); CHECK(g_n[DC_C_EJECT] == n + 1, "U4 held again: off"); I.lock = 0;
    at_three(DC_X_PLAYS); g_where = 0; xrun(400); g_where = 900; xrun(600); n = g_n[DC_C_EJECT]; HELD(3000); CHECK(g_n[DC_C_EJECT] == n && SAYS("THE ROOM HEARS IT. HOLD AGAIN: EMPTY"), "U5 the room hears it: it asks, however long it is held");
    xrun(3000); HELD(800); CHECK(g_n[DC_C_EJECT] == n, "U5 too late: it asks once more"); HELD(800); CHECK(g_n[DC_C_EJECT] == n + 1 && H.side < 0 && !dc_press(&H, &I, DC_K_PLAY, 0, 0), "U5 held again in time: off, and PLAY 1 is deck 1's at once");
    at_three(DC_X_NONE); n = g_n[DC_C_EJECT]; HELD(1500); at_three(DC_X_PLAYS); I.give = 1; HELD(1500); CHECK(g_n[DC_C_EJECT] == n, "U6 no song there, or a hand-over runs: nothing"); I.give = 0; xrun(1500); CHECK(g_n[DC_C_EJECT] == n, "U6 also not afterwards");
}
/* TRACK SEARCH, and CUE let go */
static void track_search(void)
{
    int n;
    at_three(DC_X_STANDS); n = g_n[DC_C_BEGIN]; int ok = dc_press(&H, &I, DC_K_BEGIN, 0, 0); xstep(); CHECK(ok && g_n[DC_C_BEGIN] == n + 1, "B1 TRACK SEARCH back: to the start of the song");
    CHECK(dc_press(&H, &I, DC_K_NEXT, 0, 0) && SAYS("NEXT SONG: CHOOSE IT, SHIFT + LOAD"), "B1 on: it says how the next song comes"); n = g_n[DC_C_BEGIN]; dc_press(&H, &I, DC_K_BEGIN, 0, 1); xstep(); CHECK(g_n[DC_C_BEGIN] == n + 1, "B1 with SHIFT: the same, as on decks 1 and 2"); n = g_n[DC_C_SEARCH]; ok = dc_press(&H, &I, DC_K_SON, 0, 0); dc_search_up(&H); xstep(); CHECK(ok && g_n[DC_C_SEARCH] == n + 2, "B1 SEARCH pressed and let go");
    at_three(DC_X_PLAYS); n = g_n[DC_C_BEGIN]; I.loop = 2; dc_press(&H, &I, DC_K_BEGIN, 0, 0); CHECK(SAYS("FIRST END THE LOOP: RELOOP/EXIT"), "B2 in a loop: first out of it"); I.loop = 0; I.follow = DC_FW_WILL; dc_press(&H, &I, DC_K_BEGIN, 0, 0); xstep(); CHECK(g_n[DC_C_BEGIN] == n, "B2 while it waits for its bar: nothing"); I.follow = 0;
    at_three(DC_X_LOADS); dc_press(&H, &I, DC_K_BEGIN, 0, 0); ok = SAYS("THE SONG IS STILL LOADING"); at_three(DC_X_NONE); dc_press(&H, &I, DC_K_NEXT, 0, 0); CHECK(ok && SAYS("NO SONG ON DECK 3: SHIFT + LOAD"), "B3 no song there yet: it says so");
    n = g_n[DC_C_CUE_UP]; dc_cue_up(&H); xstep(); CHECK(g_n[DC_C_CUE_UP] == n + 1, "B4 CUE let go");
}
/* ---- SYNC while it plays, and another MASTER ---- */
static struct song g_r[2], g_own; static double g_rbpm[2], g_first[2];
/* Deck 3 plays to the room of deck a from second 5 on. At second 20: how = 0 a push by hand of `ms`, 1 the slider by `ms` thousandths of a %; SYNC at 24.
 * how = 2: deck b, its beats `ms` beside those of a, is the MASTER from 20 on. -> how far off at the end; the fastest it ever left the room's tempo from 20 on, in % */
static double again(double ba, double bb, double bpm, int how, double ms, int beats, double *after, double *steepest, double *widest, int *time)
{
    static struct dc_sync s; struct dc_do o; struct dc_look l; double t = 5, done = 0, wide = 0, steep = 0, last = 0; int b = 0, st = -1, did = 0; struct bm_grid gr[2], gc = { .read = g_read, .ctx = &g_own, .n = 700 };
    g_rbpm[0] = ba; g_rbpm[1] = bb; g_first[0] = 213; g_first[1] = 213 + ms * (how == 2); memset(&E, 0, sizeof E); E.t = t; memset(&l, 0, sizeof l);
    for (int d = 0; d < 2; d++) { song(&g_r[d], g_rbpm[d], (int)g_first[d], 1); gr[d] = (struct bm_grid){ .read = g_read, .ctx = &g_r[d], .n = 700 }; } song(&g_own, bpm, 77, 1);
    double err = 1e9;
    for (; t < 60; t += rnd() % 40 ? 0.0101 : 0.035) {
        engine_to(t);
        double rp = 20000 + floor(t * 44100 / 64) * 64; uint32_t bar = 0; int64_t q = 0;
        if (how == 2 && t >= 20) b = 1;
        l.us = (int64_t)(t * 1e6); l.room = !bm_grid_at(&gr[b], (int32_t)rp, &q, &bar); l.room_q16 = q; l.room_bar = bar; l.room_bpm = (uint32_t)(g_rbpm[b] * 100 + 0.5); l.moves = E.moves; l.pos = (int32_t)(E.heard + 64 * E.sped);
        if (st < 0) { st = dc_sync_start(&s, &l, &gc, (uint32_t)(bpm * 100 + 0.5), 60000, 0, &o); orders(&o); continue; }
        if (!did && t >= 20) {
            did = 1; if (how == 0) dc_sync_push(&s, (int64_t)(ms * 1000)); if (how == 1) { E.tempo += ms; dc_sync_tempo(&s, (int32_t)E.tempo); }
            if (how == 2 && dc_sync_again(&s, &l, beats ? &gc : NULL, (uint32_t)(bpm * 100 + 0.5), 1, &o) >= 0) orders(&o);
        } else if (did == 1 && how < 2 && t >= 24) { did = 2; int rc = dc_sync_again(&s, &l, beats ? &gc : NULL, (uint32_t)(bpm * 100 + 0.5), 0, &o); if (rc < 0) return 1e6; orders(&o); }
        else { dc_sync_step(&s, &l, &gc, &o); orders(&o); }
        double sp = E.tempo + E.bend, k = s.k2 / 2.0, rb = (rp / 44.1 - g_first[b]) / (60000 / g_rbpm[b]), cb = (l.pos / 44.1 - 77) / (60000 / bpm), e = rb - cb / k; e -= floor(e / (k == 2 ? 0.5 : 1) + 0.5) * (k == 2 ? 0.5 : 1); err = fabs(e) * 60000 / g_rbpm[b];
        double from = how == 2 ? 20 : 24;
        if (t > from + 0.01) { double w = fabs((1 + sp / 1e5) * bpm / (g_rbpm[b] * k) - 1) * 100; if (w > wide) wide = w; if (fabs(E.tempo - last) > steep) steep = fabs(E.tempo - last); if (err > 6) done = t - from; }
        last = E.tempo;
        if (t > 55) *time = dc_sync_time(&s, &l, &gc);
    }
    *after = done; *steepest = steep; *widest = wide;
    return err;
}
static void sync_again(void)
{
    double a, st, w, worst = 0, longest = 0; int time = 0, in = 0, n = 0; char t[200];
    for (double ms = -230; ms <= 230; ms += 23) { double e = again(128, 128, 125, 0, ms, 1, &a, &st, &w, &time); if (e > worst) worst = e; if (a > longest) longest = a; in += time == DC_T_IN || time == DC_T_BEAT; n++; }
    snprintf(t, sizeof t, "Y1 pushed up to 230 ms off the beat by hand, then SYNC: on the beat within %.1f s, %.1f ms off at the end", longest, worst); CHECK(in == n && worst < 5 && longest < 3.6, t);
    worst = longest = 0; in = n = 0; for (double by = -6000; by <= 6000; by += 1500) { double e = again(128, 128, 125, 1, by, 1, &a, &st, &w, &time); if (e > worst) worst = e; if (a > longest) longest = a; in += time == DC_T_IN || time == DC_T_BEAT; n++; }
    snprintf(t, sizeof t, "Y2 its own tempo by the slider, up to 6 %% away, then SYNC: tempo and beat are back within %.1f s, %.1f ms off at the end", longest, worst); CHECK(in == n && worst < 5 && longest < 3.6, t);
    worst = longest = 0; double steep = 0, wide = 0; in = n = 0; for (double ms = -220; ms <= 220; ms += 40) { double e = again(128, 131, 125, 2, ms, 1, &a, &st, &w, &time); if (e > worst) worst = e; if (a > longest) longest = a; if (st > steep) steep = st; if (w > wide) wide = w; in += time == DC_T_IN || time == DC_T_BEAT; n++; }
    snprintf(t, sizeof t, "Y3 the MASTER moves from 128 to a deck with 131: there within %.1f s, never more than %.3f %% of tempo at once, never more than %.1f %% beside it, %.1f ms off at the end", longest, steep / 1000, wide, worst); CHECK(in == n && worst < 5 && longest < 16 && steep < 60 && wide < 3.2, t);
    double e = again(70, 70, 138, 0, 100, 1, &a, &st, &w, &time); snprintf(t, sizeof t, "Y4 twice the tempo, 138 to 70: SYNC finds a beat of it (%.1f ms, %.1f s)", e, a); CHECK(e < 5 && a < 3 && time == DC_T_IN, t);
    e = again(140, 140, 72, 0, -100, 1, &a, &st, &w, &time); snprintf(t, sizeof t, "Y4 half the tempo, 72 to 140 (%.1f ms, %.1f s)", e, a); CHECK(e < 5 && a < 3 && time == DC_T_IN, t);
    again(128, 131, 125, 2, 0, 0, &a, &st, &w, &time); CHECK(fabs(E.tempo - 4800) < 2 && E.bend == 0, "Y5 a song without beats: only its tempo goes there, in steps too");
    struct dc_sync s = { .st = DC_S_LOCKED, .tempo = 700, .goal = 700, .bpm = 12800 }; struct dc_look l = { .us = 1, .room = 1, .room_bpm = 9000, .moves = 1 }; struct dc_do o; struct dc_sync was = s;
    int far = dc_sync_again(&s, &l, NULL, 12800, 0, &o); l.room = 0; CHECK(far == -1 && dc_sync_again(&s, &l, NULL, 12800, 0, &o) == -1 && !memcmp(&s, &was, sizeof s) && !o.tempo_set, "Y6 too far away, or no room: refused, and nothing has changed");
}
