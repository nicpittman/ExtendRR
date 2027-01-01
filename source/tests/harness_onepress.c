/* harness_onepress.c -- ExtendRR bench: one BACK is one thing, modes `onepress` (song info, a test's result, RR Arcade, the demo, the
 * menu, the song list) and `onepress_fx` (the FX page), as the player is delivered: CDJ View, our list, the key rule. A key comes to every
 * module that listens; so BACK on a box may take the box away, and nothing of the others may open, change or move with it, on our side or
 * the player's (hm_key of harness_home.c is its side). The Groovebox, Deck 3 and Automix look at their BACK in modes of their own.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define OP_LOUD "BRW_OPEN|MENU_OPEN|CDJVIEW_(KEY|ZOOM|LAYOUT|CLOSED)|VISUAL_KEY|SETTING |HOME |STOCK_SCREEN"
static int op_quiet(const char *what, int up)    /* BACK, once: 1 = the player got nothing, no screen of its own came, no list and no menu of ours, and nothing said that it changed. up: CDJ View is there after it */
{
    int loud = sh_n(OP_LOUD), n = g_onkey_calls; hm_tap(0x4207); cv_play(300); for (int i = 0; up && !cv_up() && i < 12; i++) cv_play(250);
    int ok = g_onkey_calls == n && hm_at() == 1 && !W32(HM_UI + 0x14) && sh_n(OP_LOUD) == loud && (!up || cv_up());
    if (!ok) { printf("     %s: the player got %d, its screen %d, menu %u, lines %d, view %d\n", what, g_onkey_calls - n, hm_at(), W32(HM_UI + 0x14), sh_n(OP_LOUD) - loud, cv_up());
               system("grep -E '" OP_LOUD "|MENU_|FX_PAGE' /dev/shm/extendrr/extendrr.log | tail -5 | cut -c1-170 | sed 's/^/     | /'"); }
    return ok;
}
static int op_back(const char *what) { return op_quiet(what, 1); }
static int op_levels(const char *what)           /* our list or menu: one level back with each BACK, and then it is closed */
{
    int ok = 1, n = 0; do ok &= op_quiet(what, 0); while (hm_open() && ++n < 6); cv_play(1500);
    if (n > 5 || !cv_up()) { printf("     %s: %d times BACK, view %d\n", what, n + 1, cv_up()); ok = 0; }
    return ok;
}
static int op_end(void)
{
    CV(sh_n("CRASH|SIGSEGV") == 0, "OP99 nothing crashed");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
static int onepress_mode(void)
{
    static uint16_t a[CV_N], b[CV_N]; int n;
    fails = 0; mk_alone = 1;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); hm_stock(1); st_stock(1);
    cv_cfg("stacked", "browser = mods\nscreen_keys = extendrr\nshift_help = off\narcade = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(6500); CV(cv_up() && CV_LOG("KEY_RULE MENU, BROWSE"), "OP1 CDJ View is up, the rule holds");
    CV(op_back("nothing"), "OP2 nothing of ours is open: BACK in CDJ View does nothing");
    n = sh_n("CDJVIEW_INFO on"); hm_tap(0x0205); cv_play(500); CV(sh_n("CDJVIEW_INFO on") == n + 1 && op_back("song info"), "OP3 the song info is up: BACK opens and moves nothing"); if (sh_n("CDJVIEW_INFO on") > sh_n("CDJVIEW_INFO off")) hm_tap(0x0205);
    cv_play(500); hm_tap(0x0208); int up = hm_open(); CV(up && op_levels("our list"), "OP4 our song list: each BACK is one level, then it is closed and the decks are there");
    hm_tap(0x020a); up = st_open("MODS"); CV(up && op_levels("our menu"), "OP5 our menu: BACK closes it");
    hm_tap(0x020a); st_open("MODS"); mk_row("More", "RR Arcade"); mk_press(0x4206); cv_play(2500); up = CV_LOG("ARCADE") && cv_up(); int m = sh_n("ARCADE closed"); hm_tap(0x4206); cv_play(900); cv_snap(a);
    CV(up && op_back("RR Arcade") && sh_n("ARCADE closed") == m, "OP6 a page of RR Arcade: BACK goes back one page in it"); cv_snap(b); CV(cv_differ(a, b, 0, 0, 800, 480, 1) > 500, "OP6b and that is what the picture shows");
    hm_shift_back(); cv_play(900); if (cv_boot()) { mk_key(0x4103, 1, 0, 0); hm_tap(0x0208); mk_key(0x4103, 1, 2, 0); cv_play(1200); }
    CV(hm_at() == 1, "OP7 SHIFT + BACK: out of it");
    cv_cfg("stacked", "browser = mods\nscreen_keys = extendrr\nshift_help = off\narcade = on\ndemo = start\n"); cv_play(2500); up = CV_LOG("DEMO starts"); CV(up && op_back("the demo") && CV_LOG("DEMO ends: BACK"), "OP8 the demo: BACK ends it");
    return op_end();
}
static int onepress_fx_mode(void)
{
    fails = 0; mk_alone = 1;
    pr_sites(); cv_setup(); pr_calls(); riser_stubs(); hm_stock(1);
    jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)fm_getpos); W32(0x39f8820) = CV_ENTRY(0);
    static const uint32_t W[][2] = { { 0x6ad94, 0xe5903008 }, { 0x6ad98, 0xe5930040 }, { 0x6ad9c, 0xe12fff1e }, { 0x6ac2c, 0xe5903008 }, { 0x6ac30, 0xe5d30038 }, { 0x6ac34, 0xe12fff1e },
        { 0x4dfd4, 0xe92d4038 }, { 0x4dfd8, 0xe59f40a8 }, { 0x4e088, 0x10d64bc }, { 0x4e08c, 0x10d64c0 }, { 0x508e0, 0xe5903014 }, { 0x508e4, 0xe5910000 } };
    map_page(0x4e000); map_page(0x50000); map_page(0x6a000); for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    W32(0x10d64c8) = 0; W32(0x10d64d4) = 14000; for (int i = 0; i < 128; i++) g_wet[i] = 0.01f;
    fm_vt[2] = (uint32_t)(uintptr_t)fm_pass; fm_off[0] = (uint32_t)(uintptr_t)fm_vt; fm_off[1] = 44100;
    fm_obj[0] = 0x3ca8f8 + 8; fm_obj[1] = 44100; fm_obj[7] = 214; fm_obj[0x40 / 4] = 3; ((uint8_t *)fm_mgr)[156] = 1; fm_mi()[60] = 1; fm_level(1.f); fm_on(0); fm_players(); stub(0x2bfa34, fm_switch);
    cv_cfg("stacked", "browser = mods\nscreen_keys = extendrr\nshift_help = off\nfx_page = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(6500); CV(cv_up() && CV_LOG("FX_PAGE ready"), "OX1 CDJ View is up, the FX page is ready");
    static uint16_t a[CV_N], b[CV_N]; static const char *const SIZE[] = { "full screen", "small", "with decks" };
    for (int s = 0; s < 3; s++) {
        char c[160], t[120]; snprintf(c, sizeof c, "browser = mods\nscreen_keys = extendrr\nshift_help = off\nfx_page = on\nfx_page_size = %s\n", SIZE[s]);
        cv_cfg("stacked", c); cv_play(1500); cv_snap(a);
        mk_key(0x4491, 0, 0, 0); mk_key(0x4492, 0, 0, 0); cv_play(700); mk_key(0x4491, 0, 2, 0); mk_key(0x4492, 0, 2, 0); cv_play(400); cv_snap(b);
        int up = cv_differ(a, b, 0, 0, 800, 480, 1) > 20000;
        snprintf(t, sizeof t, "OX2 the FX page, %s: both BEAT keys open it", SIZE[s]); CV(up, t);
        int one = op_back("the FX page"); cv_snap(b);
        snprintf(t, sizeof t, "OX3 the FX page, %s: one BACK closes it, the decks are there and nothing opens", SIZE[s]); CV(one && cv_differ(a, b, 0, 0, 800, 200, 1) < 60000 && !hm_open(), t);
        snprintf(t, sizeof t, "OX4 the FX page, %s: the next BACK does nothing", SIZE[s]); CV(op_back("no page"), t);
    }
    return op_end();
}
