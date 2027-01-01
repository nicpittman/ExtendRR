/* harness_fxchain.c -- ExtendRR bench: harness modes `fxchain`, `fxchain_refused`, `fxchain_nomem` (two effects in a row on the FX page,
 * src/mods/beatx/fx_chain.c). Included by harness.c after harness_fx.c, whose stand-ins, keys and song it uses.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's own effect adds 0.01, as in the fx mode. For the loudness at the end it adds twice the song instead, about what
 * the player's ECHO comes to at LEVEL 1/2 on made-up music: louder than full scale long before ours has it.
 */
#define FC_ECHO  (0x3ca8f8 + 8)                                      /* the vtables of the player's effects */
#define FC_TRANS (0x3c53b8 + 8)
#define FC_REVERB (0x3c3fe8 + 8)
enum { FXC_FIRST = 19 };
static void fc_to(int cur) { for (int i = 0; i < 36; i++) mk_key(0x4206, 1, 4, -1); fm_take(cur >= FXC_FIRST ? cur - 7 : cur); }       /* the cursor, from the first tile on: 0 .. 11, the chains 19 .. 24, the ways out 25 .. 27 (the row between is off); and a push */
static void fc_again(void) { mk_key(0x4103, 1, 0, 0); fm_press(0x4206, 0); mk_key(0x4103, 1, 2, 0); usleep(150000); }                       /* SHIFT + push */
static int fc_log(const char *name)                                  /* the log is searched with grep -E, where a + is not itself */
{
    char l[70]; const char *plus = strchr(name, '+');
    snprintf(l, sizeof l, "FX_PAGE chosen: %.*s%s%s$", plus ? (int)(plus - name) : 30, name, plus ? "[+]" : "", plus ? plus + 1 : "");
    return pr_log(l, 1000);
}
static void fxc_start(const char *more)
{
    static const uint32_t W[][2] = { { 0x6ad94, 0xe5903008 }, { 0x6ad98, 0xe5930040 }, { 0x6ad9c, 0xe12fff1e }, { 0x6ac2c, 0xe5903008 }, { 0x6ac30, 0xe5d30038 }, { 0x6ac34, 0xe12fff1e },
        { 0x4dfd4, 0xe92d4038 }, { 0x4dfd8, 0xe59f40a8 }, { 0x4e088, 0x10d64bc }, { 0x4e08c, 0x10d64c0 }, { 0x508e0, 0xe5903014 }, { 0x508e4, 0xe5910000 } };
    pr_sites(); cv_setup(); pr_calls(); riser_stubs();
    jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)fm_getpos);
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    map_page(0x4e000); map_page(0x50000); map_page(0x6a000);
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    W32(0x10d64c8) = 0; W32(0x10d64d4) = 14000;
    g_fx_nowrite = 0; for (int i = 0; i < 128; i++) g_wet[i] = 0.01f;
    fm_vt[2] = (uint32_t)(uintptr_t)fm_pass; fm_off[0] = (uint32_t)(uintptr_t)fm_vt; fm_off[1] = 44100;
    fm_obj[0] = FC_ECHO; fm_obj[1] = 44100; fm_obj[7] = 214; fm_obj[0x40 / 4] = 3;       /* ECHO, 1/2 a beat */
    ((uint8_t *)fm_mgr)[156] = 1;
    fm_mi()[60] = 1; fm_level(1.f); fm_on(0);
    if (FL_WORD) { lz_player(); system("echo 'rrfx = on' > /dev/shm/extendrr/cmedia/usb1/sda/ExtendRR.txt"); lz_file(22050, 1, 16); }
    fm_players(); cv_cfg("off", more);
}
/* the riser, a chain and the Lizard button's word, all at once. Bits of fl_round that ask the player's own effect to be silent are not asked where one is in the chain */
static void fc_loud(void)
{
    static const struct { int cur; const char *name; uint32_t vt; float loud; } T[3] = { { 19, "ECHO+GATE", FC_ECHO, 2.f }, { 20, "REVERB+GATE", FC_REVERB, 2.f }, { 24, "FILTER+CRUSH", FC_TRANS, 0.f } };
    static const float GAIN[3] = { 0.25f, 0.98f, 1.4f };
    int bad = 0, over = 0, all = 0;
    fl_make(); fm_level(1.f); fl_loud();
    for (int t = 0; t < 3; t++) {
        fm_on(0); if (!fm_page()) fm_open();
        fc_to(T[t].cur); CV(fc_log(T[t].name), "L0 taken"); fm_obj[0] = T[t].vt; usleep(1500000);
        fl.loud = T[t].loud;
        for (int g = 0; g < 3; g++) {
            fl_round(GAIN[g], 0, 0); float in = fl.in, full = fmaxf(1.f, in);
            for (int word = 0; word <= FL_WORD; word++) {
                int b = fl_round(GAIN[g], 1, word) & ~(T[t].vt != FC_TRANS ? 4 | 8 : 0); bad |= b; all++;
                printf("     %-11s song %.2f, with the riser %.3f, with the chain%s %.3f%s%s\n", T[t].name, GAIN[g], in, word ? " and the word" : "", word ? fl.top : fl.out, (word ? fl.top : fl.out) > full ? " OVER" : "", b ? " BAD" : "");
                if ((word ? fl.top : fl.out) > full) over++;
            }
        }
    }
    fl.loud = 0; for (int i = 0; i < 128; i++) g_wet[i] = 0.01f;
    printf("     %d rounds, not as it should be: %d\n", all, bad);
    CV(!over, "L1 riser + chain + the button's word: no peak above the song's (with the riser) or full scale, whichever is higher");
    CV(!(bad & (128 | 64)), "L2 FX OFF: no click, it rings out, then the song bit for bit");
    CV(!(bad & ~(128 | 64)), "L3 CHANNEL away and back, MIC ON: as with one effect");
}
static int fxchain_mode(const char *mode)
{
    int refused = !strcmp(mode, "fxchain_refused"), nomem = !strcmp(mode, "fxchain_nomem"), n; double open, shut;
    fails = 0;
    fxc_start(nomem ? "splash = off\nfx_more = off\nfx_page_size = small\nfx_tap = stack\nfx_chains = on\nfx_page_bench = nochain\n" : refused ? "splash = off\nfx_more = off\nfx_page_size = small\nfx_tap = stack\nfx_chains = on\n" : "splash = off\nfx_more = off\nfx_page_size = small\nfx_tap = stack\nfx_chains = on\nfxeq = on\nriser = on\ninstant_sample = on\n");
    if (refused) W32(0x508e0) = 0xe5903018;                          /* the FX page's own check: the tempo is kept elsewhere */
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(1500000);
    if (refused) {
        CV(pr_log("FX_CHAINS refused: no FX page", 500) && CV_LOG("MODULE fx_page REFUSED") && CV_LOG("MODULE fx_chains REFUSED") && CV_LOG("BEATX ready"), "R1 no FX page: no chains either, the rest runs");
        fm_on(1); CV(fm_all(200, 1), "R2 the player's effect as ever");
        CV(fm_open() == 4 && !fm_page(), "R3 SHIFT + COLOR FX is the player's, no page");
        CV(CV_LOG("CORE_READY"), "M4 core ready"); fm_end(); return fails ? 1 : 0;
    }
    CV(CV_LOG("MODULE fx_chains ON"), "C1 the row is on");
    fm_on(1); int a = fm_all(400, 1); fm_on(0); int b = fm_all(200, 0);
    CV(a && b, "C2 nothing chosen: FX ON is the player's effect bit for bit, FX OFF the song bit for bit");
    CV(fm_open() == 0 && fm_page(), "C3 the page opens");
    if (nomem) {
        CV(CV_LOG("FX_PAGE no memory for chains"), "N1 the log says so");
        fc_to(19); fc_to(24); CV(!CV_LOG("FX_PAGE chosen"), "N2 no chain can be taken, OWN asks nothing");
        fm_on(1); CV(fm_all(100, 1), "N3 the player's effect, bit for bit"); fm_on(0);
        fc_to(7); CV(fc_log("TRANS GATE"), "N4 one effect at a time can"); fm_obj[0] = FC_TRANS; fm_on(1); fm_all(100, 2);
        fc_to(1); CV(fc_log("ECHO") && pr_log("FX_PAGE TRANS GATE is off: not enough memory", 1000) && fm_isup(), "N5 a second one takes its place, and the line says why");
        CV(CV_LOG("CORE_READY"), "M4 core ready"); fm_end(); return fails ? 1 : 0;
    }
    /* from ECHO a row down is RHYTHM, two the chains */
    fm_level(0.5f); fm_rows(2); fm_take(-1);
    CV(fc_log("ECHO+GATE") && !CV_LOG("SELECT_APPLIED") && fm_isup(), "C4 SHIFT + turn goes to the row of chains; ECHO+GATE plays, the player stays on its ECHO");
    fm_all(100, 2); fm_take(0); fm_all(60, 2); CV(!fm_isup() && fm_all(200, 0), "C5 pushed again, FX OFF: the song bit for bit"); { unsigned l = fm_lit_at(4, 6, 26); CV(!l, "C5b nothing is lit"); }
    fm_take(0); fm_all(100, 2); fm_gate(1400, 18900 / 4., &open, &shut); printf("     ECHO+GATE: open %.3f, shut %.3f\n", open, shut);
    CV(open > 0.9 && shut > 0.2 && shut < 0.3, "C6 FX ON, LEVEL half way: the gate chops what the player's ECHO made, in 1/16 on the grid, the gaps not silent yet");
    fm_level(1.f); fm_all(60, 2); fm_gate(1400, 18900 / 4., &open, &shut); CV(open > 0.9 && shut < 0.1, "C6b LEVEL full right: silent gaps, and between them it is open"); fm_level(0.5f); fm_all(60, 2);
    CV(fm_press(0x4492, 0) == 2, "C7 BEAT is the player's, for its ECHO");
    fm_level(0.f); fm_all(60, 2); CV(fm_all(300, 1), "C8 LEVEL at 0: what the player makes at LEVEL 0, bit for bit"); fm_level(0.5f); fm_all(60, 2);
    fm_obj[0] = FC_TRANS; fm_all(200, 2); CV(fm_all(100, 1), "C9 while the player is on another effect the second one keeps out"); fm_obj[0] = FC_ECHO; fm_all(60, 2);
    fm_mgr[1] = 1; fm_all(3, 2); CV(fm_blk() == 1, "C10 the channel switch moves: only the player's own is left in the last block"); fm_mgr[1] = 0; fm_all(20, 2);
    /* the ways out: ECHO OUT, then BACKSPIN, then CUT */
    mk_key(0x4103, 1, 0, 0); mk_key(0x448b, 0, 0, 0); fm_all(1200, 2);
    { double e = 0; for (int i = 0; i < 100; i++) { fm_blk(); for (int j = 0; j < 128; j++) e += fm_out[j] * fm_out[j]; } printf("     held for 1.7 s: %.4f\n", sqrt(e / 12800)); CV(sqrt(e / 12800) < 0.1, "W1 ECHO OUT: the song is gone, and the player's effect with it"); }
    n = g_onkey_calls; mk_key(0x448b, 0, 2, 0); CV(g_onkey_calls == n + 2, "W2 let go: the player gets one press, FX OFF"); mk_key(0x4103, 1, 2, 0);
    fm_on(0); fm_all(9000, 2); CV(fm_all(200, 0), "W3 it rings out: the song bit for bit");
    if (!fm_page()) fm_open();
    fc_to(27); fm_on(1); fm_all(700, 2); mk_key(0x4103, 1, 0, 0); mk_key(0x448b, 0, 0, 0); fm_all(1100, 2);
    { int none = 1; for (int j = 0; j < 128; j++) none &= fm_out[j] == 0.f; CV(none, "W4 BACKSPIN: after two beats silence, both effects are gone"); }
    mk_key(0x448b, 0, 2, 0); mk_key(0x4103, 1, 2, 0); fm_on(0); usleep(150000); fm_all(60, 2); CV(fm_all(100, 0), "W5 FX OFF: the song");
    fm_on(1); { unsigned l = fm_lit_at(4, 6, 26); printf("     ECHO+GATE, lit: %#x\n", l); CV(l == (1u << 1 | 1u << 7), "C5c a ready-made pair lights its two effects, not itself"); } fm_all(700, 2); fm_gate(1400, 18900 / 4., &open, &shut); CV(open > 0.9 && shut > 0.2 && shut < 0.3, "W6 FX ON again: the chain");
    fc_to(25); n = g_onkey_calls; mk_key(0x4103, 1, 0, 0); mk_key(0x448b, 0, 0, 0); CV(g_onkey_calls == n + 3, "W7 CUT: the player switches off at once");
    fm_all(3, 2); fm_all(30, 2); CV(fm_all(50, 0), "W8 and nothing is left of the two"); mk_key(0x448b, 0, 2, 0); mk_key(0x4103, 1, 2, 0); fm_on(0); fm_all(10, 2);
    /* two of ours */
    if (!fm_page()) fm_open();
    fc_to(24); fc_to(5); fm_take(0); CV(fc_log("CRUSH+GATE") && pr_log("SELECT_APPLIED type=2", 1000) && fm_isup(), "C11 OWN: CRUSH, then GATE: both play, the player stands on TRANS");
    fm_all(100, 2); fm_take(0); fm_all(100, 2); CV(fm_all(200, 0), "C12 pushed again, FX OFF: the song bit for bit"); fm_take(0); fm_all(400, 2);
    n = g_onkey_calls; fm_press(0x4492, 0); CV(g_onkey_calls == n, "C13 BEAT is the gate's: its next pattern"); fm_press(0x4491, 0);
    fm_level(0.f); fm_all(9000, 2); CV(fm_all(300, 0), "C14 LEVEL at 0: the song bit for bit"); fm_level(0.5f);
    /* OWN */
    fm_on(0); fm_all(9000, 2);
    fc_again(); fc_to(10); fm_take(-40); CV(fc_log("FILTER+CRUSH"), "O1 SHIFT + push on OWN: FILTER first; after it only ours can be chosen, the first of them is CRUSH");
    fm_all(400, 2); fm_on(0); fm_all(9000, 2); CV(fm_all(100, 0), "O2 it plays, and rings out: the song");
    fc_again(); fc_to(1); mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); usleep(200000); CV(fm_page(), "O3 BACK while choosing: a step back, the page stays");
    mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); usleep(200000); mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); usleep(400000); CV(!fm_page(), "O4 and out of it, the third closes the page");
    /* the setting while it runs, under a chain that plays */
    fm_open(); fc_to(19); usleep(1500000); fm_all(200, 2);
    cv_cfg("off", "splash = off\nfx_more = off\nfx_page_size = small\nfx_tap = stack\nfx_chains = off\nfxeq = on\nriser = on\ninstant_sample = on\n");
    CV(pr_log("MODULE fx_chains PAUSED", 2000), "S1 switched off while a chain plays"); usleep(300000);
    fm_all(700, 2); CV(fm_all(200, 1), "S2 the player's ECHO alone, bit for bit");
    fm_on(0); fc_to(19); fm_all(10, 2); CV(fm_page() && fm_all(100, 0), "S3 the page is as it was: there the ways out follow the effects");
    cv_cfg("off", "splash = off\nfx_more = off\nfx_page_size = small\nfx_tap = stack\nfx_chains = on\nfxeq = on\nriser = on\ninstant_sample = on\n"); CV(pr_log("MODULE fx_chains ON again", 2000), "S4 and on again"); usleep(300000);
    fc_loud();
    CV(CV_LOG("CORE_READY"), "M4 core ready"); fm_end();
    return fails ? 1 : 0;
}
