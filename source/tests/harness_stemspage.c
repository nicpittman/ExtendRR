/* harness_stemspage.c -- ExtendRR bench: harness mode `stemspage` (src/mods/stems/stempage.c, stemctl.c): the STEMS page on the player's screen, the pads
 * with their lights, the levels, the moves and the ways out, over the player's own PLAY screen. Included by harness.c after the groovebox's: the player with
 * its lights and banks is harness_stemsctl.c's, the plane on the screen harness_groove.c's. SWAP DRUMS needs two songs in time: studio/tests/sim-stems.test.js.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define SP_CFG(more) SETCFG("rrfx = on\nsplash = off\ntips = off\nbrowse = off\nview = player\nscreen_keys = extendrr\nstems_media = " SB_ROOT "\nmenu_fb = " FAKEFB1 "\n" more)
static int sp_hold(unsigned ch) { mk_key(0x4113, ch, 0, 0); usleep(700000); int n = g_onkey_calls; mk_key(0x4113, ch, 2, 0); usleep(1000000); return g_onkey_calls - n; }
static int sp_pads(const char *want) { sc_refresh(0); const char *p = sc_pads_x(0); int ok = !strncmp(p, want, strlen(want)); if (!ok) printf("    lights %s, not %s\n", p, want); return ok; }
static int sp_wait(int h) { for (int i = 0; i < 30; i++) { if ((int)ffb_var.xres == 792 && (int)ffb_var.yres == h && ffb_blank == FB_BLANK_UNBLANK) break; usleep(50000); } return gq_box(h); }
/* A short BEAT LOOP press enters at once; its page arrives on the control thread. */
static int sp_press(unsigned ch) { mk_key(0x4113, ch, 0, 0); mk_key(0x4113, ch, 2, 0); return sp_wait(190); }
static int sp_entry_done(void)
{
    for (int i = 0; i < 40; i++) {
        sc_refresh(0);
        int all = 1;
        for (int p = 0; p < 4; p++) all &= sc_led(17 + (unsigned)p, 1) == 1 && sc_rgb(17 + (unsigned)p, 1) == 0x28;
        if (all) return 1;
        usleep(25000);
    }
    return sp_pads("1 1 1 1 ");
}
/* A no-stems hold opens a live bank's page too; its no-stems message follows only after the worker refuses the bank. */
static int sp_wait_no_stems(int before) { for (int i = 0; i < 40; i++) { if (CTLN("STEMS_PAGE open, deck 1: no stems for this song") == before + 1) return 1; usleep(50000); } return 0; }
static int sp_gone(void) { for (int i = 0; i < 40; i++) { if (ffb_blank != FB_BLANK_UNBLANK) return 1; usleep(50000); } return 0; }
static int stemspage_mode(void)
{
    int n, lit = 0, dark = 0; fails = 0; mk_alone = 1;                    /* screen_keys = extendrr: MENU alone is ours */
    stm_engine(1); g_stm_noise = 1; ffb_init(); ffb_x = ffb_y = 0; cv_stock();
    W32(UI_WINDOW + 16) = CV_ENTRY(0); cv_screen(0, 0); up_page(UI_BROWSE);      /* the player shows its PLAY screen */
    sc_objects(); g_onkey_extra = sc_stock_key; SCREC(0) = 1; SCREC(1) = 1; sb_build();
    SP_CFG("stems = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(700000); sc_refresh(0); sc_refresh(1); usleep(500000);
    MCHECK(GLOG("CORE_READY") && GLOG("STEMS on") && !GLOG("STEMS_PAGE no place"), "SP1 core ready, stems on, the page has its keys and its place among the panels");
    SC_MODE(0) = 0; n = sp_hold(1); MCHECK(GLOG("STEMS_PAGE open, deck 1: no stems for this song") && sp_wait(190), "SP2 no song: the page is there and says so");
    MCHECK(n == 1 && dq_tap(0x4117, 1, 0) == 2, "SP3 and the pads are the player's"); n = dq_tap(0x4207, 0, 0); MCHECK(!n && sp_gone() && GLOG("STEMS_PAGE closed \\(BACK\\)"), "SP4 BACK closes it, the player gets nothing of it");
    MCHECK(dq_tap(0x4207, 0, 0) == 2, "SP5 without the page BACK is the player's");

    SCLOAD(0, 982, "/usb1/sda1/Contents/x/T4_wav48.wav"); MCHECK(GLOG("STEMS_MIX deck 1 ready"), "SP6 a song with stems");
    SC_MODE(0) = 0; sp_press(1); MCHECK(GLOG("STEMS_PAGE open, deck 1$") && sp_entry_done(), "SP7 BEAT LOOP pressed: the page, then all four pads steadily lit green");
    n = dq_tap(0x4117, 1, 0); for (int i = 0; i < 30; i++) { sc_refresh(0); if (sc_led(17, 1) == 1 && sc_rgb(17, 1) == 0xff) lit++; else if (sc_led(17, 1) != 1) dark++; usleep(50000); }
    MCHECK(!n && lit > 5 && dark > 5 && LASTM("vocal MUTED"), "SP8 pad 1 before the timing is checked: it is set and still heard, so its pad flashes amber");
    MCHECK(sc_confirm() && sp_pads("0 1 1 99") && sc_rgb(18, 1) == 0x28, "SP9 the timing is checked: dark, the other two green, pad 4 dark");
    mk_key(0x4118, 1, 0, 0); usleep(100000); n = 0; for (int i = 0; i < 10; i++) n += gq_turn(-1); int c = g_onkey_calls; mk_key(0x4118, 1, 2, 0); n += g_onkey_calls - c;
    MCHECK(!n && LASTM("vocal MUTED, drums on, harmonics 25 %|vocal MUTED, drums on, harmonics 50 %") && sp_pads("0 1 1 99"), "SP10 pad 2 held, ten steps down: the melody at half, its pad stays lit, the player gets nothing of it");
    n = dq_tap(0x4119, 1, 1); MCHECK(!n && LASTM("vocal MUTED, drums on, harmonics MUTED \\(SHIFT . pad 3: only drums\\)") && sp_pads("0 99 1 99|") + sp_pads("0 0 1 99") + sp_pads("0 99 1 99") > 0, "SP11 SHIFT + pad 3: only the drums");
    n = dq_tap(0x4119, 1, 1); MCHECK(!n && LASTM("vocal on, drums on, harmonics (on|50 %)"), "SP12 again: all back");
    n = gq_turn(1) + gq_turn(1); int still = LASTM("SHIFT . pad 3"); n += dq_tap(0x4206, 0, 0); MCHECK(!n && still && LASTM("vocal on, drums MUTED, harmonics MUTED \\(VOICE ONLY\\)"), "SP13 TURN only chooses, PUSH does it: VOICE ONLY");
    MCHECK(sc_hb(0) == 1, "SP14 BEAT LOOP beats while something is off");
    n = dq_tap(0x0409, 0, 0); MCHECK(!n && sp_wait(22) && !dq_tap(0x411a, 1, 0) && LASTM("BYPASS on"), "SP15 TRACK MARK: a thin line, and the pads are stems still"); dq_tap(0x411a, 1, 0);
    n = gq_turn(1); MCHECK(n == 1, "SP16 the knob is the player's meanwhile"); n = dq_tap(0x0409, 0, 0); MCHECK(!n && sp_wait(190), "SP17 TRACK MARK: the page again");
    mk_shift_menu(); usleep(700000); int menu = (int)ffb_var.xres != 792; n = sp_pads("1 "); mk_shift_menu(); usleep(700000); if ((int)ffb_var.xres != 792) dq_tap(0x4207, 0, 0); MCHECK(menu && n && sp_wait(190), "SP18 our menu opens over it and the page comes back after it");
    n = dq_tap(0x4207, 1, 1); int gone = sp_gone(); MCHECK(!n && gone && sp_pads("1 99 99 99") && LASTM("VOICE ONLY|pad 4: bypass off") && dq_tap(0x4118, 1, 0) == 2, "SP19 SHIFT + BACK: closed, lights and pads the player's at once, what is off stays off");
    MCHECK(sc_hb(0) == 1, "SP20 and BEAT LOOP says it still");
    SC_MODE(0) = 0; sp_press(1); dq_tap(0x4112, 1, 0); MCHECK(sp_gone() && GLOG("STEMS_PAGE closed \\(a pad mode key\\)") && sp_pads("1 99 99 99"), "SP21 HOT CUE: the pads are hot cues, the page has gone");

    SC_MODE(0) = 0; sp_press(1); mk_key(0x4119, 1, 0, 0);                 /* a pad is down while the song changes */
    SCLOAD(0, 997, "/usb1/sda1/Contents/x/T1_wav44.wav"); c = g_onkey_calls; mk_key(0x4119, 1, 2, 0);
    MCHECK(g_onkey_calls == c && LASTM("vocal on, drums on, harmonics on \\(track load") && sp_wait(190) && sp_pads("1 99 99 99"), "SP22 another song while a pad is held: all of it plays, the pads are the player's, the page stays");
    MCHECK(dq_tap(0x4117, 1, 0) == 2, "SP23 its pads need BEAT LOOP again");
    SCLOAD(0, 982, "/usb1/sda1/Contents/x/T4_wav48.wav"); SC_MODE(0) = 0; sp_press(1);
    MCHECK(!dq_tap(0x4117, 1, 0) && LASTM("vocal MUTED"), "SP24 a live bank: its pads switch the new song's parts");
    SCREC(0) = 6; usleep(800000); MCHECK(LASTM("vocal on, drums on, harmonics on \\(track unloaded") && sp_pads("1 99 99 99") && !sc_hb(0), "SP25 the song goes, as when its stick is pulled: nothing is off, the lights are the player's, the page says it");
    sp_hold(1); MCHECK(sp_gone() && GLOG("BEAT LOOP held again"), "SP26 BEAT LOOP held on the no-stems page once more closes it");
    /* 981 has a valid index and a deliberately broken FLAC page. It must never
     * leave the pads armed after the cache gives the song back to the player. */
    const int before = CTLN("STEMS_PAGE open, deck 1: no stems for this song");
    SCLOAD(0, 981, "/usb1/sda1/Contents/x/T1_wav44.wav");
    SC_MODE(0) = 0; sp_hold(1);
    MCHECK(GLOG("STEMS_CACHE deck 1 refused: vocal page 0: no STREAMINFO") && sp_wait_no_stems(before) &&
           sp_pads("99 99 2 99") && dq_tap(0x4117, 1, 0) == 2,
           "SP26b bad FLAC page: the player keeps its pads and the page explains why");
    dq_tap(0x4207, 0, 0); sp_gone();
    SCLOAD(0, 982, "/usb1/sda1/Contents/x/T4_wav48.wav"); SC_MODE(0) = 0; sp_hold(1); n = sp_wait(190); dq_tap(0x4117, 1, 0); SP_CFG("stems = off\n"); usleep(1500000);
    MCHECK(n && sp_gone() && dq_tap(0x4117, 1, 0) == 2 && LASTM("vocal on, drums on, harmonics on"), "SP27 stems = off with the page open: gone, the pads and the whole song are the player's");
    SP_CFG("stems = on\nstems_page = off\n"); usleep(1500000); SC_MODE(0) = 0; sp_hold(1); MCHECK(ffb_blank != FB_BLANK_UNBLANK && !dq_tap(0x4117, 1, 0) && LASTM("vocal MUTED") && gq_turn(1) == 1, "SP28 stems_page = off: the pads only, the knob is the player's");
    MCHECK(!GLOG("CRASH|SIGSEGV"), "SP29 nothing broke");
    system("grep -E 'STEMS_(PAGE|CTL|MUTE|BANK)|STEMS_CACHE deck 1 refused|PANEL|SIG|CRASH' /dev/shm/extendrr/extendrr.log | cut -c1-170 | tail -50 | sed 's/^/    | /'");
    printf("RESULT %s\n", fails ? "FAIL" : "ALL_PASS");
    return fails ? 1 : 0;
}
