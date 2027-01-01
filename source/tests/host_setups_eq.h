/* host_setups_eq.h -- ExtendRR: host test of the profiles, the EQ: two styles, and OWN with its borders. Part of host_setups_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What it does to the numbers of the EQ itself: host_mixer_test.c, Q16 and Q17.
 */
#ifdef SU_MINE                                   /* the test for several own profiles: MY OWN is one of them */
#define eq_read mine
#else
#define eq_read su_read
#endif
static void own(int who, int low, int high) { int k[EQC_N] = { eqc_nearest(EQC_LOW, low), 0, eqc_nearest(EQC_HIGH, high), 0 }; eqc_middle(k); xrr_mixer_set_eq_deck(who, EQP_CUSTOM, k); }
static int own_is(int d, int low, int high) { int m[EQC_N]; memcpy(m, t_own[d], sizeof m); eqc_middle(m); return xrr_mixer_eq(d) == EQP_CUSTOM && eqc_value(EQC_LOW, t_own[d][EQC_LOW]) == low && eqc_value(EQC_HIGH, t_own[d][EQC_HIGH]) == high && !memcmp(m, t_own[d], sizeof m); }
static void eq_lines(void)
{
    static su_item it[SU_ITEMS]; static char buf[SU_TEXT]; char raw[SU_EQ_RAW] = "", again[SU_EQ_RAW] = "", t[SU_EQ_TEXT]; int n, bad, strange, rows, fine = 1;
    static const char OFF[] = "eq_style = stock\n";
    fresh(""); own(1, 180, 2500); xrr_mixer_set_eq_deck(2, EQP_PRECISE_, NULL);
    size_t len = su_write(buf, sizeof buf, &rows); buf[len] = 0;
    CHECK(strstr(buf, "\neq_style = own 180 2500 / precise\n") && eq_read(buf, len, &strange) == rows && !strange && !su_changes(SU_MINE, it), "PR90 OWN with moved borders and PRECISE on deck 2: both stand in the file, and nothing would change");
    eq_read(OFF, sizeof OFF - 1, NULL); n = su_changes(SU_MINE, it);
    CHECK(n == 1 && has(it, n, "EQ style STOCK") && su_set(SU_MINE, &bad) == 1 && !bad && !t_two && !t_live[LV_EQ] && !su_changes(SU_MINE, it), "PR91 a profile with the stock EQ: both decks have it");
    own(EQ_BOTH, 400, 6000); xrr_mixer_set_eq_deck(EQ_BOTH, EQP_STOCK, NULL); eq_read(buf, len, NULL); n = su_changes(SU_MINE, it);
    CHECK(n == 1 && has(it, n, "EQ style OWN 180-2500 / PRECISE") && su_set(SU_MINE, &bad) == 1 && !bad && own_is(0, 180, 2500) && xrr_mixer_eq(1) == EQP_PRECISE_ && !su_changes(SU_MINE, it), "PR92 one's own: the borders, their middle and deck 2's style are back, also when OWN was somewhere else since");
    CHECK(su_back(it) == 1 && has(it, 1, "EQ style STOCK") && su_undo(&bad) == 1 && !bad && !t_two && su_back(it) == 1 && has(it, 1, "EQ style OWN 180-2500 / PRECISE") && su_undo(&bad) == 1 && !bad && own_is(0, 180, 2500) && xrr_mixer_eq(1) == EQP_PRECISE_, "PR93 back, and back once more: STOCK, and before it the two styles");
    own(EQ_BOTH, 200, 2500); n = su_changes(SU_MINE, it); CHECK(n == 1 && su_set(SU_MINE, &bad) == 1 && su_undo(&bad) == 1 && !bad && own_is(0, 200, 2500) && own_is(1, 200, 2500), "PR94 OWN with other borders is another setting, and comes back with them");
    len = su_write(buf, sizeof buf, &rows); buf[len] = 0; CHECK(strstr(buf, "\neq_style = own 200 2500\n"), "PR95 the same OWN on both decks stands there once");
    t_iso = 1; eq_read("eq_style = own 180 2500 / precise\n", 34, NULL); n = su_changes(SU_MINE, it); eq_read("eq_style = stock / +12 db\n", 26, NULL); CHECK(!n && su_changes(SU_MINE, it) == 1 && has(it, 1, "EQ style STOCK / +12 DB"), "PR96 with the stock ISOLATOR: not what would switch it off, but +12 DB on one deck"); t_iso = 0;
    t_can = 0; CHECK(!su_changes(SU_MINE, it), "PR97 where one deck cannot have its own: not offered"); t_can = 1;
    t_eqbad = 2; CHECK(!su_set(SU_MINE, &bad) && bad == 1 && own_is(0, 200, 2500) && own_is(1, 200, 2500), "PR98 deck 2 refuses: deck 1 has what it had"); t_eqbad = 0;
#ifdef SU_MINE                                   /* the join has a profile STOCK: the menu's own word for each row */
    fresh("mixer = on\n"); own(1, 180, 2500); xrr_mixer_set_eq_deck(2, EQP_PRECISE_, NULL); su_set(SU_STOCK, &bad);
    CHECK(!bad && xrr_mixer_eq(0) == EQP_STOCK && xrr_mixer_eq(1) == EQP_STOCK && !su_changes(SU_STOCK, it), "PR130 the profile STOCK: the stock EQ on both decks");
    CHECK(su_undo(&bad) && !bad && own_is(0, 180, 2500) && xrr_mixer_eq(1) == EQP_PRECISE_, "PR131 and back: both decks as before");
#endif
    static const char *const NO[] = { "own 180", "own 1 2 3 4", "own x", "own 180 2500 loud", "own 0 2500", "own 180 2500 sub sub", "wide /", "/ wide", "wide / wide", "sub / wide / sub", "loud", "/", "own 180 2500 / precise / precise / precise / precise / precise / own" };
    for (unsigned i = 0; i < sizeof NO / sizeof *NO; i++) { n = snprintf(buf, sizeof buf, "eq_style = %s\n", NO[i]); if (eq_read(buf, (size_t)n, &strange) != 0 || strange != 1) { fine = 0; printf("  %s: read\n", NO[i]); } }
    CHECK(fine, "PR99 what cannot be read is passed over, as every line");
    own(EQ_BOTH, 200, 2500);
    CHECK(su_eq_parse("OWN  91 800\t9999  Sub /+12 dB", raw) && (su_eq_words(raw, t, sizeof t), !strcmp(t, "own 90 800 6000 sub / +12 db")) && su_eq_parse("own", raw) && (su_eq_words(raw, t, sizeof t), !strcmp(t, "own 200 2500")), "PR100 by hand: any case and spaces, the nearest border; only own: the borders it has");
    for (int f = 0; f < 4; f++) for (int l = 0; l < eqc_count(EQC_LOW); l++) for (int m = 0; m < eqc_count(EQC_MID); m++) for (int h = 0; h < eqc_count(EQC_HIGH); h++) {
        int k[EQC_N] = { l, m, h, f }; xrr_mixer_set_eq_deck(1 + (m & 1), EQP_CUSTOM, k);
        fine &= su_eq_raw(raw) && (su_eq_words(raw, t, sizeof t), strlen(t) < sizeof t - 1) && su_eq_parse(t, again) && !strcmp(raw, again);
    }
    CHECK(fine, "PR101 every place of OWN, on either deck: written and read it is the same");
    unsigned r = 5; size_t z = strlen(t);
    for (int i = 0; i < 20000; i++) { char x[SU_EQ_TEXT] = ""; memcpy(x, t, z); for (int j = 0; j <= i % 5; j++) { r = r * 1103515245u + 12345u; x[(r >> 8) % z] = (char)(r >> 16); } if (su_eq_parse(x, raw)) { su_eq_words(raw, buf, SU_EQ_TEXT); fine &= su_eq_parse(buf, again) && !strcmp(raw, again); } }
    CHECK(fine, "PR102 20000 damaged lines: what is still read can be written again");
    fresh(""); own(1, 180, 2500); int first = su_eq_now(0), k[EQC_N] = { 0 }, last = 0;
    for (int i = 0; i < SU_EQ_MOST + 20; i++) { k[EQC_LOW] = i % 16; k[EQC_MID] = i / 16; k[EQC_HIGH] = 2; xrr_mixer_set_eq_deck(EQ_BOTH, EQP_CUSTOM, k); last = su_eq_now(-1); fine &= last < SU_EQ + SU_EQ_MOST; }
    eq_read(OFF, sizeof OFF - 1, NULL); n = su_changes(SU_MINE, it); own(1, 180, 2500); xrr_mixer_set_eq_deck(2, EQP_STOCK, NULL);
    CHECK(fine && first >= SU_EQ && last == -1 && !n && su_eq_now(0) == first && su_changes(SU_MINE, it) == 1, "PR103 more states in one night than there is room for: a new one stays as it is, the ones before still count");
}
