/* harness_deckfour.c -- ExtendRR tests: 4 DECKS over the real engine (mode deckc_four): deck 4 comes and goes beside a deck 3 that the room hears;
 * both extra decks on the faders of their own sides, as delivered (mode deckc_sides); and 2, 3 or 4 decks from the first page of the menu (mode deckc_row).
 * Included by harness_deckc.c, whose player this is; the knobs are those of harness_deckleft.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * dq.third is the master divided by the headphones at any click of our decks, and both are in the headphones: so while deck 4 is measured deck 3 stands.
 */
#define DF_CFG(n) DQ_CFG("deckc_left = 500\ndeckc_fader = mic knobs\ndeckc_decks = " n " decks\ndeckc = mix\n")
static float df_most(void) { float m = 0; for (int i = 0; i < 12; i++) { const float v = dl_third(); if (v > m) m = v; } return m; }          /* of many clicks, so of both decks */
static void deckc_four(void)
{
    char p[200]; float a, b; int n;
    dq_fresh(); DF_CFG("3"); dt_wait("DECKC on", 6000); usleep(5000000); ((int (*)(void *, uint32_t))(uintptr_t)W32(MIC_SLOT_ENABLE))(0, 0); usleep(200000);
    dl_song(); dl_mic(MIC_SLOT_EQHI, 0); dl_mic(MIC_SLOT_EQHI, .6f); a = dl_third(); snprintf(p, sizeof p, "DF1 3 decks: SHIFT + LOAD 2 is deck 3, the room hears it on MIC EQ HI (%.3f)", a); MCHECK(a > .05f, p);
    dq_fresh(); DF_CFG("4"); n = dt_wait("DECKC deck 4 is on", 6000); b = dl_third(); snprintf(p, sizeof p, "DF2 4 DECKS: deck 4 comes, deck 3 is as loud as before (%.3f)", b); MCHECK(n && dl_near(a, b) && !DLOG("DECKC (off|STOPPED)"), p);
    dq_tap(0x4310, 2, 1); n = dt_wait("comes, side 2", 6000); MCHECK(n && DLOG("DECKC the next lines are of deck 4") && dl_near(dl_third(), a), "DF3 SHIFT + LOAD 2: a song on deck 4, deck 3 plays on"); usleep(2500000);
    dq_fresh(); n = dq_tap(0x4101, 2, 0); MCHECK(n == 0 && dt_wait("DECKC plays from", 3000), "DF4 PLAY 2 is deck 4's, and it plays"); usleep(2000000);
    dl_mic(MIC_SLOT_EQHI, 0); b = df_most(); snprintf(p, sizeof p, "DF5 MIC EQ HI all the way left: nothing of ours in the room, also not deck 4, which plays (%.3f)", b); MCHECK(b < .01f, p); n = dq_tap(0x4101, 1, 0); usleep(500000); MCHECK(n == 0, "DF5 PLAY 1 stops deck 3 alone"); dl_mic(MIC_SLOT_EQLOW, 0); dl_mic(MIC_SLOT_EQLOW, .6f); b = dl_third(); snprintf(p, sizeof p, "DF5 MIC EQ LOW from its left end up: deck 4, as loud as deck 3 at the same place (%.3f)", b); MCHECK(dl_near(a, b), p);
    dq_tap(0x4101, 1, 0); usleep(500000); dl_mic(MIC_SLOT_EQHI, .6f); usleep(4000000); MCHECK(!DLOG("DECKC (STOPPED|too much|off)") && !DLOG("SIG|CRASH"), "DF6 both play in the room, nothing stops");
    dq_fresh(); DF_CFG("3"); n = dt_wait("DECKC deck 4 is off, deck 3 goes on", 6000); b = dl_third(); snprintf(p, sizeof p, "DF7 3 DECKS again: deck 4 goes, deck 3 plays on as loud as before (%.3f)", b); MCHECK(n && dl_near(a, b), p);
    MCHECK(dq_tap(0x4101, 2, 0) == 2, "DF7 PLAY 2 is the player's again"); DQ_SHOW();
    DQ_CFG("deckc_left = 500\ndeckc = off\n"); usleep(4000000); MCHECK(!dq_threads(&n) && dq_tap(0x4101, 1, 0) == 2, "DF8 off: no thread is left, PLAY 1 is the player's");
}
/* As delivered: FADER 1 and 2, TRIM and EQ of a side work the deck that the side works. Decks 1 and 2 keep theirs, and the master is those two bit for bit
 * for as long as nobody has raised a fader for deck 3 or 4 */
static float ds_has(int d, unsigned id) { float f; memcpy(&f, dl_at(d, id), 4); return f; }
static int ds_as_was(int d) { const int ok = ds_has(d, DL_TRIM) == .38f && ds_has(d, DL_HI) == .5f && ds_has(d, DL_MID) == .5f && ds_has(d, DL_LOW) == .5f && ds_has(d, DL_FADER) == 1; if (!ok) printf("    deck %d: %.3f %.3f %.3f %.3f %.3f\n", d + 1, ds_has(d, DL_TRIM), ds_has(d, DL_HI), ds_has(d, DL_MID), ds_has(d, DL_LOW), ds_has(d, DL_FADER)); return ok; }
static void ds_fader(int d, float to) { dl_side = d; dl_move(DL_FADER, dl_hand[d], to); dl_side = 0; }
static void ds_knob(int d, unsigned id, float from, float to) { dl_side = d; dl_move(id, from, to); dl_side = 0; }
/* DECK 1/2 with 4 decks: a tap goes 1, 2, 3, 4 and on to 1, and only the side of that deck changes. heard: how loud the room has deck 3, which plays on */
static void ds_deck_key(float heard)
{
    static const struct { int left, right, ours; } W[] = { { 1, 4, 1 }, { 1, 2, 0 }, { 3, 2, 1 }, { 3, 4, 1 }, { 1, 4, 0 }, { 1, 2, 0 }, { 3, 2, 1 }, { 3, 4, 1 } };
                                                 /* twice round, from 3 and 4 with deck 4 in the hand. ours 0 = the player's own DECK 1/2 has to change too, 1 to 2 or 2 to 1: that press is the player's */
    char p[200]; int (*its)(int) = (int (*)(int))ar_find("xrr_deckc_side"); if (!its) { MCHECK(0, "DS11 which deck a side works can be read"); return; }
    if (its(0) != 3) { dq_tap(0x4104, 1, 0); usleep(300000); }
    if (its(1) != 4) { dq_tap(0x4104, 2, 0); usleep(300000); }
    dq_tap(0x4124, 2, 0); usleep(300000); MCHECK(its(0) == 3 && its(1) == 4, "DS11 the left side works deck 3, the right one deck 4, touched last");
    for (int i = 0; i < 8; i++) {
        const int got = dq_tap(0x420e, 0, 0); if (got) W32(ACTIVE_DECK) = 3 - W32(ACTIVE_DECK);          /* the player does with it what it always does */ usleep(400000);
        snprintf(p, sizeof p, "DS12 DECK 1/2, tap %d: the left side is deck %d's (%d), the right one deck %d's (%d), the player got %d", i + 1, W[i].left, its(0), W[i].right, its(1), got); MCHECK(its(0) == W[i].left && its(1) == W[i].right && got == (W[i].ours ? 0 : 2) && (its(0) > 2 || its(1) > 2 || W32(ACTIVE_DECK) == 2), p);
    }
    MCHECK(dq_tap(0x4124, 1, 0) == 0 && dq_tap(0x4124, 2, 0) == 0, "DS12 and the buttons of both sides go with it"); usleep(300000);
    const float now = dl_third(); snprintf(p, sizeof p, "DS13 twice round: deck 3 sounds on as loud as before (%.3f, %.3f), decks 1 and 2 have what they had", heard, now); MCHECK(dl_near(heard, now) && ds_as_was(0) && ds_as_was(1) && !dl_jumps, p);
}
static void deckc_sides(void)
{
    char p[220]; float a, b; int n; unsigned m;
    cv_fader(1, 1); usleep(300000);              /* FADER 2 is up in this one, as FADER 1 */
    ((int (*)(void *, uint32_t))(uintptr_t)W32(MIC_SLOT_ENABLE))(0, 0); dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc_decks = 4 decks\ndeckc = mix\n"); n = dt_wait("DECKC deck 4 is on", 9000); usleep(5000000);
    MCHECK(n && ds_as_was(0) && ds_as_was(1), "DS1 4 DECKS and nothing else set: decks 1 and 2 as they were"); m = dq.master;
    dq_tap(0x4310, 1, 1); n = dt_wait("comes, side 1", 6000); usleep(3000000); dq_tap(0x4310, 2, 1); n &= dt_wait("comes, side 2", 6000); usleep(3000000);
    n &= dq_tap(0x4101, 1, 0) == 0; n &= dq_tap(0x4101, 2, 0) == 0; usleep(3000000); MCHECK(n && dq.clicks > 3, "DS2 SHIFT + LOAD 1 is deck 3, SHIFT + LOAD 2 deck 4, and PLAY 1 and 2 play them in the headphones");
    ds_fader(0, .5f); ds_fader(1, .5f); ds_fader(0, .8f); ds_fader(1, .8f); ds_knob(1, DL_LOW, .5f, .2f); ds_knob(1, DL_LOW, .2f, .5f); ds_knob(0, DL_HI, .5f, .8f); ds_knob(0, DL_HI, .8f, .5f);
    MCHECK(ds_as_was(0) && ds_as_was(1) && dq.master == m && !dq.left, "DS3 both faders to the half and up again, LOW 2 and HI 1 turned: decks 1 and 2 have nothing of it, and the master is those two bit for bit");
    ds_fader(0, 0); ds_fader(1, 0); usleep(400000); MCHECK(dq.master == m, "DS4 both all the way down: still bit for bit");
    dq_tap(0x4101, 1, 0); usleep(500000); ds_fader(1, .7f); a = dl_third(); snprintf(p, sizeof p, "DS5 deck 3 stands, FADER 2 up to 700: the room hears deck 4 at %.2f of it (%.2f), decks 1 and 2 as they were", a, lh_volume(.7f)); MCHECK(dl_near(a, lh_volume(.7f)) && dq.master > m && ds_as_was(0) && ds_as_was(1), p);
    dq_fresh(); n = dq_tap(0x4104, 2, 0); usleep(600000); b = dl_third(); snprintf(p, sizeof p, "DS6 VINYL 2: the right side is deck 2's again; deck 4 sounds on as loud as before (%.3f, %.3f), deck 2 has what it had", a, b); MCHECK(!n && dl_near(a, b) && ds_as_was(1) && !dl_jumps, p);
    ds_fader(1, .85f); MCHECK(ds_as_was(1) && dl_near(dl_third(), a), "DS7 FADER 2 from 700 to 850: deck 2 has 1000, so it waits, and deck 4 does not move either");
    ds_fader(1, 1); ds_fader(1, .6f); MCHECK(ds_has(1, DL_FADER) == .6f && dl_near(dl_third(), a) && !dl_jumps, "DS7 up to 1000 and down: deck 2 follows, without a jump"); ds_fader(1, 1);
    dq_tap(0x4104, 2, 0); usleep(500000); ds_fader(1, .9f); MCHECK(ds_as_was(1) && dl_near(dl_third(), a), "DS8 VINYL 2 again: deck 4 has 700, FADER 2 at 900 waits"); ds_fader(1, .4f); b = dl_third(); MCHECK(dl_near(b, lh_volume(.4f)) && ds_as_was(1), "DS8 past 700: it follows, deck 2 stays");
    ds_fader(1, 0); usleep(400000); dq_tap(0x4101, 2, 0); dq_tap(0x4101, 1, 0); usleep(1500000); ds_fader(0, .7f); b = dl_third(); snprintf(p, sizeof p, "DS9 deck 4 stands, FADER 1 up to 700: deck 3 the same way (%.2f)", b); MCHECK(dl_near(b, lh_volume(.7f)) && ds_as_was(0) && ds_as_was(1), p);
    ds_deck_key(b);
    dq_fresh(); DQ_CFG("deckc_left = 500\ndeckc = off\n"); n = dt_wait("DECKC off", 4000); usleep(2500000); int thread; MCHECK(n && !dq_threads(&thread) && ds_as_was(0) && ds_as_was(1) && !dl_jumps, "DS10 off while the room hears deck 3 and both sides are theirs: decks 1 and 2 have to the bit what they had");
    m = dq.master; usleep(1000000); MCHECK(dq.master == m && !dq.left && !dq.step && !DLOG("SIG|CRASH"), "DS10 and the master is those two bit for bit"); DQ_SHOW();
}
/* menu > Number of decks, pressed as a DJ presses it: the row stands on the first page, and the real deck 3 and 4 come and go by it */
static int dr_to(const char *n)                  /* the open menu: that row to n. 1 = the row says it */
{
    int ok = mk_open() && mk_row("MODS", "Number of decks"); mk_press(0x4206);
    for (int way = 1; way >= -1; way -= 2) for (int i = 0; i < 4 && strcmp(mr.val, n); i++) { mk_turn(way); mr_read(300); }
    ok = ok && !strcmp(mr.val, n); mk_press(0x4206); mk_shut();
    return ok;
}
static void deckc_row(void)
{
    char p[200]; int n, stray = 0;
    dq_fresh(); DQ_CFG("menu_rows = on\ndeckc_left = 500\n"); usleep(1500000);
    n = mk_open() && mk_row("MODS", "Number of decks"); snprintf(p, sizeof p, "DR1 as delivered: the row is on the first page and says 3 (%s, %s), and no extra deck runs before its first song", mr.page, mr.val); MCHECK(n && !strcmp(mr.page, "MODS") && !strcmp(mr.val, "3") && !DLOG("DECKC on"), p); mk_shut();
    n = dr_to("3"); MCHECK(n && dt_wait("DECKC on", 9000), "DR2 the row chosen at 3: deck 3 comes"); MCHECK(!DLOG("DECKC deck 4 is on"), "DR2 and deck 4 does not");
    dq_fresh(); n = dr_to("4"); MCHECK(n && dt_wait("DECKC deck 4 is on", 9000), "DR3 to 4: deck 4 comes as well");
    dq_fresh(); n = dr_to("3"); MCHECK(n && dt_wait("DECKC deck 4 is off, deck 3 goes on", 9000), "DR4 back to 3: deck 4 goes, deck 3 stays");
    dq_fresh(); n = dr_to("2"); MCHECK(n && dt_wait("DECKC off", 9000), "DR5 to 2: both are gone"); usleep(2500000);
    MCHECK(!dq_threads(&stray) && dq_tap(0x4101, 1, 0) == 2 && !DLOG("SIG|CRASH"), "DR5 no thread is left, PLAY 1 is the player's"); DQ_SHOW();
}
