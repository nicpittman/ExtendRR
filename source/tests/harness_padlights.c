/* harness_padlights.c -- ExtendRR bench: harness modes `padlights`, `padlights_alone` (no other user of the LED hook), `padlights_stems` (stems mode has the pads), `padlights_refused` (the pad light show, src/mods/padlights).
 * Included by harness.c after harness_stemsctl.c (the LED round and its records), harness_jump.c and harness_practice.c
 * (two decks on a 140 BPM grid, whose beat i is at i x 428.57 + 74 ms).
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
static double pl_beat(int d) { return ((double)jf_now_pos(d) / 44.1 - 74) / (6000000.0 / 14000); }
static unsigned pl_lit(int d) { sc_refresh(d); unsigned m = 0; for (unsigned p = 0; p < 4; p++) if (sc_led(17 + p, (unsigned)d + 1) == 1) m |= 1u << p; return m; }
static int pl_stock(int d, const char *want) { sc_refresh(d); return !strcmp(sc_pads(d), want); }
/* looks for ms at a deck in the middle of its beats: how many times pad 1..4 did not follow the bar; *n = looks */
static int pl_follow(int d, int ms, int *n)
{
    int bad = 0; *n = 0;
    for (long t0 = jf_ms(); jf_ms() - t0 < ms; usleep(9000)) {
        double a = pl_beat(d); unsigned m = pl_lit(d); double b = pl_beat(d); long i = (long)a;
        if (a - (double)i < 0.25 || b - (double)i > 0.65) continue;
        ++*n; bad += m != 1u << (i & 3);
    }
    return bad;
}
static volatile int pl_game_lit;
static int pl_game(int d, uint32_t *colour) { colour[3] = 0x3c96ff; return d ? -1 : pl_game_lit; }
static void pl_tap(unsigned id, unsigned ch) { pr_key(id, ch, 0); pr_key(id, ch, 2); }

static int padlights_mode(const char *mode)
{
    static const uint32_t W[][2] = PADL_WORDS;
    static uint32_t rcp[64], objs[8];
    int fails = 0, n = 0, alone = !strcmp(mode, "padlights_alone"), stems = !strcmp(mode, "padlights_stems"), refused = !strcmp(mode, "padlights_refused");
    pr_sites(); jf_setup(0, 0); pr_calls();
    map_page(0x269000); map_page(0x25c000); map_page(0x470000); map_page(0x26e000); map_page(0x47000);
    { uint32_t w[5] = { 0xe92d41f0, 0xe1a05001, 0xe8bd41f0, 0xe51ff004, (uint32_t)(uintptr_t)s_bj }; memcpy((void *)0x476fc, w, sizeof w); __builtin___clear_cache((char *)0x476fc, (char *)0x476fc + sizeof w); }
    stub(0x26e618, (void *)s_uiled); W32(0x470f00) = 0x26e618;
    if (stems) {                                                    /* its players, with the two things a deck reader looks at */
        stm_engine(1); sb_build(); g_onkey_extra = sc_stock_key;
        uint32_t list = W32(W32(0x10d68b0) + 12); for (uint32_t d = 0; d < 2; d++) W32(W32(list + 4 * d)) = 0x3c9a70;
    }
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    if (refused) W32(0x25c990) = 0xe5920014u;                       /* the state is somewhere else in the record */
    sc_objects();
    rcp[0] = 0x46afc0; objs[0] = (uint32_t)(uintptr_t)sc_pl[0]; objs[1] = (uint32_t)(uintptr_t)sc_pl[1];
    rcp[0x3c / 4] = (uint32_t)(uintptr_t)objs; rcp[0x44 / 4] = 5; W32(0x187266c) = (uint32_t)(uintptr_t)rcp;
    for (int d = 0; d < 2; d++) *(uint32_t *)((char *)sc_inn[d] + 0x30) = (uint32_t)(uintptr_t)fake_dj;
    jf_noise = 1; jf_play2 = 0; jf_put(0, 20 * 18900, 0); jf_put(1, 8 * 18900, 0);
    #define PLCFG(more) SETCFG("rrfx = on\nbrowse = off\nsplash = off\njump_remember = off\n" more)
    if (stems) PLCFG("stems = on\nstems_media = " SB_ROOT "\njump = on\npad_lights = beat\n");
    else if (alone) PLCFG("jump = off\npad_lights = show\n");
    else if (refused) PLCFG("jump = on\npad_lights = beat\n");
    else PLCFG("jump = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000); pr_load(0, 11); pr_load(1, 12);
    if (refused) {
        MCHECK(pr_log("PADLIGHTS_REFUSED 0x25c990 holds e5920014", 0) && pr_log("MODULE pad_lights REFUSED", 0), "PLR1 the panel's code is not the known one: refused, logged");
        usleep(2000000); MCHECK(pl_stock(0, "1 99 99 99 | 1 99 99 99"), "PLR2 the lights are the player's");
        goto done;
    }
    if (alone) {
        MCHECK(pr_log("PADLIGHTS ready, over the player.s own lights", 4000), "PLA1 nobody else uses the hook: straight over the player's own lights"); usleep(400000);
        unsigned seen = 0; for (int i = 0; i < 200; i++) { seen |= pl_lit(0); usleep(10000); }
        MCHECK(seen == 15 && pl_stock(1, "1 99 99 99 | 1 99 99 99"), "PLA2 the show uses all four pads of the deck that plays, the other one is left alone");
        jf_put(1, jf_now_pos(0) - 8 * 18900, 0); jf_play2 = 1; PLCFG("jump = off\npad_lights = chase\n"); usleep(700000); int good = 0; n = 0;
        for (int i = 0; i < 200; i++) {
            double h = pl_beat(0) * 2; h -= (double)(long)h;            /* the middle of a half beat, but not the flash on the one */
            if (h > 0.3 && h < 0.6) { unsigned a = pl_lit(0), b = pl_lit(1); n++; good += ((b & 1) << 3 | (b & 2) << 1 | (b & 4) >> 1 | (b & 8) >> 3) == a && a; }
            usleep(9000);
        }
        MCHECK(n > 25 && good == n, "PLA3 chase: deck 2 runs the other way round"); printf("INFO %d of %d\n", good, n);
        goto done;
    }
    if (stems) {
        MCHECK(pr_log("PADLIGHTS ready, over the lights of another module", 4000) && pr_log("JUMP page LEDs: through the (stems module|pad light show)", 2000), "PLS1 on top of the stems hook, beat jump's lights in between");
        SCLOAD(0, 982, "/usb1/sda1/Contents/x/T4_wav48.wav");
        MCHECK(pr_log("STEMS_MIX deck 1 ready", 4000), "PLS2 a track with stems"); usleep(400000);
        MCHECK(!pl_follow(0, 2000, &n) && n > 20, "PLS3 no stems mode: the pads follow the beat");
        SC_MODE(0) = 0; pr_key(0x4113, 1, 0); usleep(550000); pr_key(0x4113, 1, 1); pr_key(0x4113, 1, 2); usleep(3500000);
        int bad = 0; for (int i = 0; i < 150; i++) { bad += pl_lit(0) != 15; usleep(10000); }
        MCHECK(pr_log("stems mode on", 0) && !bad, "PLS4 stems mode, long after the press: pads 1 to 3 show the stems and pad 4 the full song, all the time"); printf("INFO %d of 150 looks differ\n", bad);
        goto done;
    }
    MCHECK(pl_stock(0, "1 99 99 99 | 1 99 99 99") && !pr_log("PADLIGHTS", 0) && pr_log("JUMP page LEDs: ui::Player::checkLedStat hooked", 2000), "PL1 not set: the player's own lights, beat jump has the hook");
    PLCFG("jump = on\npad_lights = beat\n");
    MCHECK(pr_log("PADLIGHTS ready, over the lights of another module", 4000), "PL2 switched on while the player runs: ready"); usleep(400000);
    int bad = pl_follow(0, 4000, &n); printf("INFO %d looks, %d not on the beat\n", n, bad);
    MCHECK(n > 60 && !bad, "PL3 pad 1 to 4 follow the bar of the deck that plays");
    MCHECK(pl_stock(1, "1 99 99 99 | 1 99 99 99"), "PL4 the deck that stands still keeps its own lights");
    pl_tap(0x4119, 1); int own = 1; for (int i = 0; i < 100; i++) { own &= pl_stock(0, "1 99 99 99 | 1 99 99 99"); usleep(22000); }
    MCHECK(own, "PL5 a pad is pressed: its own lights for more than two seconds"); usleep(600000);
    MCHECK(!pl_follow(0, 1500, &n) && n > 15, "PL6 and then the show goes on");
    pr_key(0x4103, 1, 0); own = 1; for (int i = 0; i < 30; i++) { own &= pl_stock(0, "1 99 99 99 | 1 99 99 99"); usleep(20000); } pr_key(0x4103, 1, 2);
    MCHECK(own, "PL7 SHIFT is held: which hot cues are there can be seen");
    SC_MODE(0) = 2; own = 1; for (int i = 0; i < 50; i++) { own &= pl_stock(0, "99 99 2 99 | 99 1 99 99"); usleep(20000); }
    MCHECK(own, "PL8 the player makes a pad blink: left alone"); SC_MODE(0) = 0;
    jf_grid = 0; usleep(500000); MCHECK(pl_stock(0, "1 99 99 99 | 1 99 99 99"), "PL9 a track without beats: its own lights"); jf_grid = 1; usleep(400000);
    jf_put(1, jf_now_pos(0) - 8 * 18900, 0); jf_play2 = 1; usleep(500000); int same = 0; n = 0;
    for (int i = 0; i < 150; i++) { double f = pl_beat(0); f -= (double)(long)f; if (f > 0.25 && f < 0.6) { n++; same += pl_lit(0) == pl_lit(1); } usleep(9000); }
    MCHECK(n > 25 && same == n, "PL10 both decks on the beat: the same pad on both");
    PLCFG("jump = on\npad_lights = colour\n"); usleep(700000); int tint = 0, white = 0;
    for (int i = 0; i < 1200 && (i < 200 || !white); i++) { /* the white flash comes once in four bars */ unsigned m = pl_lit(0); for (unsigned p = 0; p < 4; p++) if (m >> p & 1) { const uint8_t *r = sc_recs + (sc_tbl[2 * (17 + p)] - 1) * 44; if (r[40] == 0xff && r[41] == 0xff && r[42] == 0xff) white++; else tint++; } usleep(10000); }
    MCHECK(tint > 80 && white > 0, "PL11 colour: coloured pads, white on the one"); 
    SC_MODE(0) = 4; JB_PAGE(0) = 1; pl_tap(0x4114, 1);
    MCHECK(pr_log("JUMP deck 1 page 3 on", 500) && (sc_refresh(0), sc_led(16, 1)) == 2, "PL12 beat jump page 3: its button still blinks"); SC_MODE(0) = 0;
    PLCFG("jump = on\npad_lights = off\n"); usleep(700000); own = 1; for (int i = 0; i < 40; i++) { own &= pl_lit(0) == 1; usleep(10000); }
    MCHECK(pr_log("PADLIGHTS off", 0) && own, "PL13 off: the player's own lights again");
    int (*lend)(int (*)(int, uint32_t *)) = (int (*)(int (*)(int, uint32_t *)))ar_find("padl_lend"); MCHECK(lend != NULL, "PL14 a game can borrow them"); if (!lend) goto done;
    lend(pl_game); pl_game_lit = 0xb; unsigned lit = pl_lit(0); const uint8_t *r3 = sc_recs + (sc_tbl[2 * (17 + 3)] - 1) * 44; /* after the round: it numbers them anew */ MCHECK(lit == 0xb && r3[40] == 0x3c && r3[41] == 0x96 && r3[42] == 0xff, "PL15 lit as the game says, in its colours, with the show off");
    pl_game_lit = 0xf; MCHECK(pl_lit(0) == 0xf && pl_stock(1, "1 99 99 99 | 1 99 99 99"), "PL16 all four again; the other deck keeps its own"); pl_game_lit = -1; MCHECK(pl_lit(0) == 1, "PL17 the game lets go: the player's own at the next round");
    pl_game_lit = 0; lend(NULL); MCHECK(pl_lit(0) == 1, "PL18 given back");
done:
    if (fails) { printf("    pads: %s\n", sc_pads(0)); system("grep -E 'PADLIGHTS|JUMP page|STEMS_CTL|STEMS_MIX' /dev/shm/extendrr/extendrr.log | cut -c1-220 | sed 's/^/    | /'"); }
    MCHECK(pr_log("CORE_READY", 0) && pr_log("MODULE rrfx ON", 0), "M4 core ready, other modules on");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails); return fails ? 1 : 0;
}
