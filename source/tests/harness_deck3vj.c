/* harness_deck3vj.c -- ExtendRR bench: harness mode `deckc_vj`: deck 3 in VJ View: its row in the strip, the three decks under the picture.
 * Included by harness_deckc.c after harness_deck3view.c, whose helpers it uses. What it looks like is tests/host_vjdecks_test.c's job; here the module
 * has to hand deck 3 over, song and all, while it plays on the beat.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int dj_box(const uint16_t *p, int y)               /* a number's tile has one of three grounds (ui/deckcolor.h, NEUTRAL), in 416 (in hand: two lines and the number take the rest) to 732 of its 840 places; the strip under it has none of them */
{
    static const uint16_t G[3] = { 27 >> 3 << 11 | 35 >> 2 << 5 | 51 >> 3, 44 >> 3 << 11 | 61 >> 2 << 5 | 92 >> 3, 223 >> 3 << 11 | 229 >> 2 << 5 | 238 >> 3 }; int n[3] = { 0 };
    for (int j = y; j < y + 30; j++) for (int x = 0; x < 28; x++) for (int g = 0; g < 3; g++) n[g] += p[j * 800 + x] == G[g];
    return n[0] > n[1] ? n[0] > n[2] ? n[0] : n[2] : n[1] > n[2] ? n[1] : n[2];
}
/* the bar at the number of the row at y: it stands on the row's lower edge and is as high as the deck is loud. -> how many lines of it are red */
static int dj_red(const uint16_t *p, int y)
{
    int n = 0;
    for (int j = y + 27; j >= y; j--, n++) for (int x = 29; x < 32; x++) { const uint16_t c = p[j * 800 + x]; if (!(c >> 11 > 24 && (c >> 5 & 63) < 28)) return n; }
    return n;
}
static int dj_rows(const char *name, int *line)           /* how many rows with a number stand at the bottom, over the help line or without it */
{
    cv_snap(dv_a); dv_save(name, dv_a); int best = 0, ground = 0; for (int y = 476; y < 480; y++) for (int x = 400; x < 800; x++) ground += dv_a[y * 800 + x] == (27 >> 3 << 11 | 35 >> 2 << 5 | 51 >> 3);          /* the line's, down to the last row */
    *line = ground > 1000 ? 22 : 0;
    for (int n = 1; n <= 3; n++) { int ok = 1; for (int d = 0; d < n; d++) ok &= dj_box(dv_a, 480 - *line - 96 + (3 - n + d) * 32) > 380; if (ok) best = n; }
    printf("    %s: %d numbers, line %d\n", name, best, *line); return best;
}
static void deckc_vj(void)
{
    pthread_t th; int line, n; pthread_create(&th, NULL, dv_screen, NULL);
    for (int d = 0; d < 2; d++) strcpy(dt_file[d].path, cv_impl[d]);
    dv_mic(0x47795c, 0); cv_cross(0.5f); jf_play2 = 1; cv_stat[1][1] = 2; cv_fader(1, 1); W32(UI_BROWSE) = UIB_MODE_PLAY; cv_ic[0][IC_XF_SIDE / 4] = cv_ic[1][IC_XF_SIDE / 4] = 0; dq_fresh();
    DV_CFG("stacked", "off\nvj_picture = lasers"); usleep(2500000); SETKEY("view", "vj view"); usleep(3500000); n = dj_rows("vj_two", &line);
    MCHECK(cv_up() && DLOG("CDJVIEW_SHOWN visualiser") && n == 0, "DJ1 VJ View with two decks: the strip as always, without number boxes");
    SETKEY("deckc", "mix"); MCHECK(dt_wait("DECKC on", 8000), "DJ2 deck 3 is switched on"); usleep(2500000); n = dj_rows("vj_ready", &line); MCHECK(n == 0, "DJ2b ready in the background: it shows nothing");
    { int (*reveal)(int) = (int (*)(int))ar_find("xrr_deckc_show"); MCHECK(reveal && !reveal(3), "DJ2c the menu's 3 decks"); } usleep(2500000); n = dj_rows("vj_empty", &line); MCHECK(n == 3 && line == 22, "DJ3 its row is there at once, empty, and the line says how a song gets there");
    W32(UI_BROWSE) = UIB_MODE_LIST; usleep(400000); int kept = dq_tap(0x4310, 2, 1) == 0, came = dt_wait("DECKC song: [0-9]+ beats, [0-9]+ hot cues, 36000 waveform columns", 8000); if (!kept || !came) DQ_SHOW();
    MCHECK(kept && came, "DJ4 a song on deck 3"); W32(UI_BROWSE) = UIB_MODE_PLAY; usleep(2000000); dq_tap(0x4101, 1, 0); usleep(8000000);
    n = dj_rows("vj_three", &line); int y = 480 - line - 32; usleep(400000); cv_snap(dv_b);
    MCHECK(n == 3 && cv_up() && cv_differ(dv_a, dv_b, 240, y, 350, 28, 1) > 200, "DJ5 it plays: three rows, and the waveform of deck 3 moves"); MCHECK(!dj_red(dv_a, y), "DJ6 only in the headphones: no red at its number");
    MCHECK(dq_intime(9000, 5000) && dq.master == 0, "DJ7 meanwhile it lies on deck 1's beats, and the master is decks 1 and 2 bit for bit"); dv_cost("VJ View, three decks"); dv_draws("VJ View, three decks");
    cv_cross(0); usleep(600000); dv_xf(0.5f); usleep(2500000); n = dj_rows("vj_air", &line); MCHECK(n == 3 && dq.master > 0 && dj_red(dv_a, 480 - line - 32) > 5, "DJ8 the crossfader opens it: red at its number, the room hears it"); cv_cross(0); usleep(600000);
    SETKEY("vj_decks", "on"); usleep(3000000); cv_snap(dv_a); dv_save("vj_decks", dv_a); int low = dv_lift(dv_a, 0, 358, 800, 432), all = dv_lift(dv_a, 0, 210, 800, 480); printf("    %d of the lighter bar in the third row, %d in all rows\n", low, all);
    MCHECK(cv_up() && low > 1000 && low == all && DLOG("VJ_DECKS on"), "DJ9 the decks under the picture are three, and the third has the lighter bar: it is in hand"); usleep(500000); cv_snap(dv_b);
    MCHECK(cv_differ(dv_a, dv_b, 330, 380, 460, 50, 1) > 200 && cv_differ(dv_a, dv_b, 0, 0, 800, 208, 1) > 2000, "DJ10 its waveform moves there, and the picture above goes on");
    dv_cost("VJ View over three decks"); dv_draws("VJ View over three decks"); MCHECK(dq_intime(9000, 5000), "DJ11 and it lies on the beats");
    SETKEY("deckc", "off"); usleep(4000000); cv_snap(dv_a); dv_save("vj_decks_off", dv_a); MCHECK(cv_up() && dv_lift(dv_a, 0, 210, 800, 480) == 0 && dq_gone(6000), "DJ12 deck 3 is switched off: two decks under the picture as always");
    SETKEY("vj_decks", "off"); usleep(2500000); n = dj_rows("vj_two_again", &line); cv_snap(dv_b); MCHECK(n == 0 && !DLOG("FELL"), "DJ13 the strip of two decks again, and nothing fell"); dv_draws("VJ View, two decks");
}
