/* harness_samples.c -- ExtendRR bench: the sample pad (src/mods/samples). Modes:
 * samples            eight tones in SAMPLES: the button, the pads, the sign on every screen, the lights, the page, the lizard button beside it
 * samples_nofolder   no folder SAMPLES: not one word of the player changed, the row says what to do
 * samples_words      a player whose HOT CUE is another one: refused, the rest runs
 * samples_fx         on top of an effect of the FX page on MASTER and the noise riser's module
 * The player, its master and its stick are harness_lizard.c's, the screens harness_cdjview.c's, the lights harness_stemsctl.c's.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define SM_MORE "slip = off\nmenu_rows = on\nstems = off\n"
#define SM_ON SM_MORE "sample_pad = on\n"
#define SM_BOX(w, h, x, y) ((int)ffb_var.xres == (w) && (int)ffb_var.yres == (h) && ffb_x == (x) && ffb_y == (y) && ffb_blank == FB_BLANK_UNBLANK)
#define SM_PANEL() SM_BOX(792, 190, 4, 290)      /* under the player's two waveforms */
static int sm_pic(const char *what)              /* what the plane is, for the one who reads the test */
{
    printf("    %s: plane %dx%d at %d,%d\n", what, (int)ffb_var.xres, (int)ffb_var.yres, ffb_x, ffb_y);
    return 1;
}
static void sm_player(int words)
{
    static const uint32_t W[][2] = SMP_WORDS; static uint32_t objs[2];
    lz_player(); up_page(0x27a000); for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    if (!words) W32(W[3][0]) = 0xe3510002u;
    sc_objects(); map_page(0x26e000); up_page(0x470000); stub(0x26e618, (void *)s_uiled); W32(0x470f00) = 0x26e618; g_onkey_extra = sc_stock_key;
    uint32_t *rcp = (uint32_t *)(uintptr_t)W32(0x187266c); for (int d = 0; d < 2; d++) { objs[d] = (uint32_t)(uintptr_t)sc_pl[d]; *(uint32_t *)((char *)sc_inn[d] + 0x30) = (uint32_t)(uintptr_t)fake_dj; SC_MODE(d) = 0; }
    rcp[0x3c / 4] = (uint32_t)(uintptr_t)objs; rcp[0x44 / 4] = 5;
}
static void sm_files(void)
{
    static const char *const NAME[] = { "1 Air horn.wav", "2 Siren.wav", "3 Clap.wav", "4 Drop.wav", "5 Kick.wav", "6 Riser.wav", "7 Vocal.wav", "8 Bell.wav", "9 One too many.wav" };
    static uint8_t f[4 * 44100 + 200]; char p[200]; int n;
    system("mkdir -p " LZ_STICK "/SAMPLES");
    for (int i = 0; i < 9; i++) { n = tone_wav(f, 22050, 2, 16, 44100, 0); snprintf(p, sizeof p, LZ_STICK "/SAMPLES/%s", NAME[i]); FILE *o = fopen(p, "wb"); fwrite(f, 1, (size_t)n, o); fclose(o); }
}
static int sm_key(unsigned id, int d) { int n = g_onkey_calls; mk_key(id, (unsigned)d + 1, 0, 0); mk_key(id, (unsigned)d + 1, 2, 0); return g_onkey_calls - n; }      /* how much of it the player got */
static int sm_hold(int d, int ms) { int n = g_onkey_calls; mk_key(0x4112, (unsigned)d + 1, 0, 0); cv_play(ms); mk_key(0x4112, (unsigned)d + 1, 1, 0); mk_key(0x4112, (unsigned)d + 1, 3, 0); cv_play(400); return g_onkey_calls - n; }
#define SM_PAD(n) (0x4117u + (unsigned)(n))
static int sm_boot(void) { return !SM_BOX(400, 40, 0, 302) && !SM_BOX(400, 40, 400, 302) && !SM_BOX(792, 40, 4, 302); }

/* Until so many ms of sound have gone through the output: on a busy machine that takes longer than the clock says. Returns how long */
static int sm_sound(int ms) { long to = (long)lz.calls + ms * 441L / 640, t = 0; while ((long)lz.calls < to && t < 20000) { usleep(5000); t += 5; } return (int)t; }

static int samples_without(const char *mode)
{
    int words = !strcmp(mode, "samples_words");
    if (words) sm_files();
    memcpy(lz_was[0], (void *)0x55000, 4096); memcpy(lz_was[1], (void *)0x76000, 4096);
    cv_cfg("off", SM_ON);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4500);
    MCHECK(lz_untouched() && W32(0x470f00) == 0x26e618, "SN1 not one word of the player is changed for it");
    if (words) MCHECK(LZ_LOG("SAMPLES_REFUSED 0x27aac8 holds e3510002, expected e3510001") && LZ_LOG("MODULE sample_pad REFUSED"), "SN2 HOT CUE is another one: refused, the log says which word");
    else MCHECK(LZ_LOG("SAMPLES no folder SAMPLES next to ExtendRR.txt") && !LZ_LOG("SAMPLES_REFUSED"), "SN2 the log says what is missing, and nothing is called refused");
    MCHECK(LZ_LOG("CORE_READY") && LZ_LOG("MODULE rrfx ON") && LZ_LOG("MODULE wave ON") && LZ_LOG("MODULE browse ON"), "SN3 the others start as always");
    MCHECK(sm_hold(0, 800) == 3 && sm_boot() && sm_key(SM_PAD(0), 0) == 2, "SN4 HOT CUE held is the player's, press, hold and release; so are the pads");
    mk_open(); int row = mk_row("More", "Sample pad"); printf("    row: %s\n", mr.val);
    MCHECK(row && (words ? !mr.val[0] || !strcmp(mr.val, "REFUSED") : !strcmp(mr.val, "NO FOLDER")), "SN5 its row is there and says it"); mk_shut();
    if (!words) { sm_files(); cv_play(9000); MCHECK(LZ_LOG("SAMPLES ready: hold hot cue") && sm_hold(0, 700) == 0 && SM_PANEL(), "SN6 a folder that comes later is found, no power-on needed"); }
    return -1;
}

static int samples_fx(void)
{
    double open, shut; int n;
    pr_sites(); cv_setup(); pr_calls(); riser_stubs(); jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)fm_getpos); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    static const uint32_t W[][2] = { { 0x6ad94, 0xe5903008 }, { 0x6ad98, 0xe5930040 }, { 0x6ad9c, 0xe12fff1e }, { 0x6ac2c, 0xe5903008 }, { 0x6ac30, 0xe5d30038 }, { 0x6ac34, 0xe12fff1e },
        { 0x4dfd4, 0xe92d4038 }, { 0x4dfd8, 0xe59f40a8 }, { 0x4e088, 0x10d64bc }, { 0x4e08c, 0x10d64c0 }, { 0x508e0, 0xe5903014 }, { 0x508e4, 0xe5910000 } };
    map_page(0x4e000); map_page(0x50000); map_page(0x6a000); for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    W32(0x10d64c8) = 0; W32(0x10d64d4) = 14000; g_fx_nowrite = 0; for (int i = 0; i < 128; i++) g_wet[i] = 0.01f;
    fm_vt[2] = (uint32_t)(uintptr_t)fm_pass; fm_off[0] = (uint32_t)(uintptr_t)fm_vt; fm_off[1] = 44100; fm_obj[0] = 0x3ca8f8 + 8; fm_obj[1] = 44100; fm_obj[7] = 214; fm_obj[0x40 / 4] = 3;
    ((uint8_t *)fm_mgr)[156] = 1; fm_mi()[60] = 1; fm_level(1.f); fm_on(0);
    sm_player(1); system("echo 'rrfx = on' > " LZ_STICK "/ExtendRR.txt"); sm_files(); lz_file(22050, 1, 16);
    cv_cfg("off", "splash = off\nfx_page_size = small\nriser = on\ninstant_sample = on\n" SM_ON);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(3500);
    MCHECK(LZ_LOG("MODULE fx_page (ON|READY)") && LZ_LOG("MODULE riser ON") && LZ_LOG("MODULE instant_sample ON") && LZ_LOG("SAMPLES ready"), "SF1 FX page, riser, lizard button and sample pad are all in");
    fm_open(); fm_level(0.5f); fm_take(6); fm_obj[0] = 0x3c53b8 + 8; fm_on(1); fm_all(100, 2); cv_play(300);
    n = sm_hold(0, 700); cv_play(300); sm_pic("FX page with the sign"); MCHECK(!n && SM_BOX(800, 190 + 22, 0, 290 - 22), "SF2 samples on with the FX page open: the page stays, the sign is a line at its edge");
    n = lz_fx_blocks(1400, &open, &shut); MCHECK(!n && open > 0.9 && shut < 0.1, "SF3 no pad pressed: the gate chops the master as before, every block as it is");
    int kept = !sm_key(SM_PAD(0), 0) && !sm_key(SM_PAD(1), 0) && !lz_press(); n = lz_fx_blocks(340, &open, &shut); printf("    in %d of 340 blocks, peak %.3f; the gate: open %.3f, shut %.3f\n", n, lz.peak, open, shut);
    MCHECK(kept && n > 330 && lz.peak > 0.3f && !lz.over && open > 0.9 && shut < 0.1, "SF4 two samples and the lizard on top of it: all of them are heard, the gate goes on, nothing above full scale"); lz_fx_blocks(80, &open, &shut);
    n = lz_fx_blocks(1400, &open, &shut); MCHECK(!n && open > 0.9 && shut < 0.1, "SF5 over: the effect alone again, bit for bit");
    return -1;
}

static int samples_all(void)
{
    static uint16_t a[CV_N], b[CV_N]; pthread_t th; int n;
    sm_files(); lz_file(22050, 1, 16);
    cv_cfg("off", SM_MORE "instant_sample = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    pthread_create(&th, NULL, lz_audio, NULL);
    cv_play(4000);
    MCHECK(!LZ_LOG("SAMPLES [0-9]") && W32(0x470f00) == 0x26e618 && sm_hold(0, 800) == 3 && sm_boot(), "S1 off: the stick is not read, HOT CUE held is the player's, no sign");
    n = mk_open() && mk_row("More", "Sample pad"); MCHECK(n && !strcmp(mr.val, "OFF"), "S2 its row says OFF"); mk_press(0x4206); cv_play(300); mk_push(); cv_play(500); sm_pic("the page"); mk_press(0x4207); mk_shut();
    cv_play(4000); MCHECK(LZ_LOG("SETTING sample_pad = on|sample_pad = on") && LZ_LOG("SAMPLES 8 of 8 sounds are in, 4000 ms of sound.* 1 more have no pad") && LZ_LOG("SAMPLES ready: hold hot cue"), "S3 PUSH opens the page, PUSH on its first field switches it on; the nine files are read, one has no pad");
    lz.talk = 0; n = lz_heard(1500); lz.talk = 1; n += lz_heard(1500); lz.talk = 0; MCHECK(n == 0 && !lz_att_wrong, "S4 not used: every block is the player's own bit for bit");
    n = sm_key(0x4112, 0); MCHECK(n == 2 && sm_boot() && sm_key(SM_PAD(0), 0) == 2 && lz_heard(150) == 0, "S5 HOT CUE tapped: press and release reach the player, the pads are its own");
    SC_MODE(0) = 2; sm_key(0x4112, 0); MCHECK(SC_MODE(0) == 0, "S5b and it does what it is for: back from the beat loops to the hot cues");

    n = sm_hold(0, 700); sm_pic("the panel, deck 1"); MCHECK(!n && SM_PANEL(), "S6a held half a second: the player gets nothing of it, the panel with all eight is there");
    n = sm_key(0x4207, 0); cv_play(500); sm_pic("the sign, deck 1"); MCHECK(!n && SM_BOX(400, 40, 0, 302), "S6 BACK, which the player does not get: the sign is over deck 1's title");
    n = sm_key(SM_PAD(0), 0); MCHECK(!n && lz_heard(300) > 60 && lz.peak > 0.16f && lz.peak < 0.24f, "S7 pad 1: kept from the player, and it sounds"); printf("    520 ms of sound took %d ms\n", sm_sound(520));
    MCHECK(lz_heard(150) == 0 && sm_key(SM_PAD(0), 1) == 2, "S7b to its end; deck 2's pads are the player's");
    lz.over = 0; lz.loud = 1; for (int i = 0; i < 4; i++) sm_key(SM_PAD(i), 0); MCHECK(lz_heard(300) > 60 && !lz.over, "S8 four at once on top of music at full scale: at or below it"); lz.loud = 0; sm_sound(550);
    n = 0; for (int i = 0; i < 60; i++) { n += sm_key(SM_PAD(i % 4), 0); usleep(20000); } printf("    520 ms of sound took %d ms\n", sm_sound(520)); MCHECK(!n && lz_heard(200) == 0, "S9 60 presses as fast as they come: none is the player's, then silence");
    lz_shift(1); n = sm_key(SM_PAD(1), 0); lz_shift(0); MCHECK(!n && lz_heard(200) == 0, "S10 SHIFT + pad: the player does not see it, so no hot cue is deleted");
    { char was[64]; sc_refresh(0); snprintf(was, sizeof was, "%s", sc_pads(0)); sc_refresh(1); printf("    lights: deck 1 %s, deck 2 %s, pad 1's colour %d\n", was, sc_pads(1), sc_rgb(17, 1)); sc_refresh(0);
      MCHECK(!strcmp(was, "1 1 1 1 | 1 1 1 1") && sc_rgb(17, 1) == 0xff && (sc_refresh(1), !strcmp(sc_pads(1), "1 99 99 99 | 1 99 99 99")), "S11 deck 1's pads and all four mode buttons are lit, deck 2's lights are the player's"); }
    sm_key(SM_PAD(2), 0); { int off = 0; for (int i = 0; i < 40; i++) { sc_refresh(0); off += sc_led(19, 1) != 1; usleep(10000); } printf("    dark in %d of 40 looks\n", off); MCHECK(off > 8 && off < 32, "S12 the pad that sounds flashes"); } sm_sound(520);
    n = lz_press(); { int h = lz_heard(300); sm_sound(520); MCHECK(!n && h > 60 && lz_heard(150) == 0, "S13 the lizard button works beside it: kept, heard, and over again"); }

    /* the sign on every screen */
    sm_hold(1, 700); sm_pic("both decks"); MCHECK(SM_BOX(792, 40, 4, 302), "S14 deck 2 as well: one sign for both");
    cv_menu(); cv_play(500); sm_pic("the menu"); MCHECK(ffb_blank == FB_BLANK_UNBLANK && (int)ffb_var.yres == 316 + 22, "S15 the MODS menu: with the sign at its edge"); cv_menu(); cv_play(500); MCHECK(SM_BOX(792, 40, 4, 302), "S15b closed: the sign as before");
    lz_shift(1); cv_play(1200); sm_pic("the sheet"); n = (int)ffb_var.yres; MCHECK(ffb_blank == FB_BLANK_UNBLANK && n > 100 && !SM_BOX(792, 40, 4, 302), "S16 the SHIFT sheet"); lz_shift(0); cv_play(500); MCHECK(SM_BOX(792, 40, 4, 302), "S16b and the sign is back");
    cv_screen(1, 0); cv_play(500); sm_pic("the player's list"); MCHECK(SM_BOX(792, 22, 4, 458), "S17 the player's list: along the foot"); cv_screen(0, 0); cv_play(500);
    lz_shift(1); n = sm_key(0x4207, 0); lz_shift(0); cv_play(500); MCHECK(!n && sm_boot() && sm_key(SM_PAD(0), 0) == 2 && sm_key(SM_PAD(0), 1) == 2, "S18 SHIFT + BACK: over on both decks, the sign is gone");
    cv_cfg("double", SM_ON "instant_sample = on\n"); cv_play(2500); cv_snap(a); jf_play = jf_play2 = 0; cv_play(6500); cv_snap(a); sm_hold(0, 700); cv_play(300); cv_snap(b);
    n = cv_differ(a, b, 386, 458, 400, 22, 1); printf("    CDJ View: %d pixels differ in the last line, right of the effects\n", n); MCHECK(cv_up() && n > 3000, "S19 CDJ View: in the last line, and the view stays");
    cv_snap(a); sm_key(SM_PAD(1), 0); cv_play(120); cv_snap(b); n = cv_differ(a, b, 386, 458, 400, 22, 1); MCHECK(n > 500, "S20 the pad that sounds lights up in it");
    sm_key(0x4115, 0); cv_play(500); MCHECK(LZ_LOG("SAMPLES deck 1: the pads are the player.s again .SLIP LOOP.") && sm_key(SM_PAD(0), 0) == 2, "S21 another pad mode button ends it at once");
    cv_cfg("off", SM_ON "instant_sample = on\nview = vj view\n"); cv_play(2500); sm_hold(1, 700); cv_snap(a); 
    MCHECK(cv_up() && sm_key(SM_PAD(2), 1) == 0 && lz_heard(200) > 40, "S22 VJ View: the view stays, deck 2's pads are samples and pick no picture"); sm_sound(520);
    lz_shift(1); n = sm_key(SM_PAD(2), 0); lz_shift(0); int h = lz_heard(200); cv_play(700); printf("    the player got %d, %d blocks of sound\n", n, h); system("grep VISUALISER /dev/shm/extendrr/extendrr.log | tail -4 | cut -c1-150 | sed 's/^/     | /'"); MCHECK(!n && h == 0 && LZ_LOG("VISUALISER pulsar"), "S22b SHIFT + a pad of deck 1 still picks one, as before");
    cv_cfg("off", SM_ON "instant_sample = on\n"); cv_play(1500); MCHECK(SM_BOX(400, 40, 400, 302), "S23 back on the player's screen: deck 2's half");
    CV_REC(1)[0] = 7; cv_play(700); cv_load(1, 18, 101); cv_play(700); MCHECK(sm_boot() && LZ_LOG("SAMPLES deck 2: .*a new song"), "S24 a new song on deck 2 ends it");
    sm_hold(0, 700); mk_choose("MODS", "All mods", 0); cv_play(700); MCHECK(sm_boot() && sm_hold(0, 700) == 3, "S25 All mods off: over, and HOT CUE held is the player's");
    mk_open(); mk_row("MODS", "All mods"); mk_flip(); mk_shut(); cv_play(700); MCHECK(sm_boot() && sm_hold(0, 700) == 0 && SM_BOX(400, 40, 0, 302), "S26 on again: it does not come back by itself, holding opens it");
    sh_computer(1); cv_play(700); MCHECK(sm_boot() && sm_key(SM_PAD(0), 0) == 2, "S27 a computer has the player: over"); sh_computer(0);
    lz.talk = 0; n = lz_heard(1000); MCHECK(n == 0 && !lz_att_wrong && !lz.over, "S28 after all that: bit for bit the player's own again");
    MCHECK(!LZ_LOG("CRASH|SIGSEGV"), "S29 nothing broke");
    lz.stop = 1; pthread_join(th, NULL);
    return -1;
}
static int samples_mode(const char *mode)
{
    int rc;
    fails = 0;
    if (strcmp(mode, "samples_fx")) { pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); sm_player(strcmp(mode, "samples_words")); system("echo 'rrfx = on' > " LZ_STICK "/ExtendRR.txt"); }
    rc = !strcmp(mode, "samples_fx") ? samples_fx() : !strcmp(mode, "samples") ? samples_all() : samples_without(mode);
    if (rc >= 0) return rc;
    system("grep -E 'SAMPLES|MASTER|sample_pad' /dev/shm/extendrr/extendrr.log | tail -40 | cut -c1-220");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
