/* harness_both.c -- ExtendRR bench: both SHIFT keys = all mods off (src/mods/menu/bothshift.c), mode `both`: from each state, and with
 * the thread hanging that would have taken the picture away. Uses harness_home.c's player, included before it.
 *
 * cv_stall: the view's thread never comes back from a call into the player. ffb_hang: whoever lights the plane never comes back
 * from the driver, with display.c's lock in its hands.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static void bs_hold(int ms) { mk_key(0x4103, 1, 0, 0); mk_key(0x4103, 2, 0, 0); cv_play(ms); mk_key(0x4103, 2, 2, 0); mk_key(0x4103, 1, 2, 0); }
static int bs_off(void) { return sh_n("BOTH_SHIFT held .*OFF rc=0"); }
static int bs_on(void) { return sh_n("BOTH_SHIFT held .*ON rc=0"); }
static int bs_dark(void) { return ffb_blank == FB_BLANK_POWERDOWN; }
static int bs_menu(void) { return ffb_blank == FB_BLANK_UNBLANK && ffb_var.xres >= 400 && ffb_var.xres != 464; }
static int bs_say(void) { return ffb_blank == FB_BLANK_UNBLANK && ffb_var.xres == 464; }      /* 460, and what makes it a width the display unit takes */

static int both_mode(void)
{
    fails = 0;
    pf_setup(); cv_setup(); cv_mixer(1); jf_tramp(0x59a78, 0xe590300c, 0xe5902010, 0, (void *)cv_getpos); W32(0x39f8820) = CV_ENTRY(0); hm_stock(1);
    cv_cfg("double", "browser = mods\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(6500);
    static const char *const NAME[] = { "CDJ View", "our song list", "the MODS menu", "a warning of the player's", "a song that loads", "the player's own list" };
    char say[160];
    CV(cv_up(), "BS1 CDJ View is up"); bs_hold(400); cv_play(700); CV(cv_up() && bs_off() == 0, "BS2 0.4 s: nothing");
    for (int i = 0; i < 6; i++) {
        if (i == 1) hm_tap(0x0208);
        if (i == 2) { cv_menu(); cv_play(400); }
        if (i == 3) { W32(MSG_STATUS) = 201; cv_play(400); }
        if (i == 4) { cv_load(0, 1, 7); cv_play(200); }
        if (i == 5) { hm_go(2, 0); cv_play(400); }
        bs_hold(640); cv_play(700); snprintf(say, sizeof say, "BS3 from %s: all mods off, and it says so", NAME[i]); CV(bs_off() == i + 1 && (bs_say() || i == 3), say);
        cv_play(4200); snprintf(say, sizeof say, "BS4 from %s: nothing of ours is left on the screen", NAME[i]); CV(bs_dark(), say);
        if (i == 3) W32(MSG_STATUS) = 0;
        if (i == 5) { hm_tap(0x0208); CV(hm_at() == 1, "BS5 BROWSE is the player's"); }
        bs_hold(640); cv_play(4800); snprintf(say, sizeof say, "BS6 and again: CDJ View is back (%s)", NAME[i]); CV(bs_on() == i + 1 && cv_up(), say);
    }
    cv_stall = 1; cv_play(300); bs_hold(640); cv_play(1500); CV(bs_off() == 7 && !cv_up() && sh_n("CDJVIEW_STALLED") == 1, "BS7 the view's thread hangs: its picture is gone all the same");
    cv_play(4200); CV(bs_dark(), "BS8 and nothing else is there"); cv_stall = 0; cv_play(1500); CV(bs_dark(), "BS9 the thread goes on: it stays away");
    bs_hold(640); cv_play(4800); CV(bs_on() == 7 && cv_up(), "BS10 and again: CDJ View is back");
    cv_cfg("off", "browser = mods\n"); cv_play(2500); ffb_hang = 1; cv_menu(); cv_play(600); int hung = !bs_dark();
    bs_hold(900); CV(hung && bs_off() == 8, "BS11 the menu's thread hangs in the driver with the plane's lock: another thread throws it");
    cv_play(1500); CV(bs_dark() && sh_n("BOTH_SHIFT .* does not go by itself") == 1, "BS12 1 s later the plane is dark, without the lock");
    hm_go(2, 0); hm_tap(0x0208); CV(hm_at() == 1, "BS13 BROWSE works, and is the player's"); int k = hm_keys; hm_tap(0x4207); CV(hm_keys == k + 2, "BS14 BACK too"); hm_go(1, 0);
    ffb_hang = 0; cv_play(5200); CV(bs_dark(), "BS15 the thread goes on: the menu closes");
    bs_hold(640); cv_play(4500); cv_menu(); cv_play(500); CV(bs_on() == 8 && ffb_blank == FB_BLANK_UNBLANK && ffb_var.xres == 400, "BS16 and again: the menu opens as ever"); cv_back(); cv_play(300);
    /* what a key opens after OFF stays, whenever it comes (25 December, on a unit: SHIFT + MENU, and the screen stayed dark) */
    {   static const int AT[] = { 1200, 2500, 3300, 4000 }; int n = sh_n("BOTH_SHIFT .* does not go by itself");
        for (int v = 0; v < 2; v++) {
            cv_cfg(v ? "double" : "off", "browser = mods\n"); cv_play(3500);
            for (int k = 0; k < 4; k++) {
                bs_hold(640); cv_play(AT[k] - 140); cv_menu(); cv_play(500); int up = bs_menu(); mk_key(0x4103, 1, 0, 0); mk_key(0x4103, 1, 2, 0); cv_play(5000 - AT[k]); int stays = bs_menu();
                snprintf(say, sizeof say, "BS18 all mods off%s, SHIFT + MENU %.1f s later: the menu is there and stays", v ? " from CDJ View" : "", AT[k] / 1000.); CV(up && stays, say);
                cv_menu(); cv_play(400); snprintf(say, sizeof say, "BS19 and closes by the same key"); CV(bs_dark(), say);
                int got = hm_keys; hm_tap(0x020a); CV(hm_keys == got + 2 && bs_dark(), "BS19 MENU alone is the player's, all mods are off");
                bs_hold(640); cv_play(4500);
            }
        }
        CV(sh_n("BOTH_SHIFT .* does not go by itself") == n, "BS20 no picture was called one that does not go"); }
    /* the picture when they are on again */
    {   static uint16_t row[800]; FILE *f = fopen("/dev/shm/extendrr/bsfb0", "wb"); for (int y = 0; y < 480 && f; y++) { for (int x = 0; x < 800; x++) row[x] = (uint16_t)(x * 31 + y); fwrite(row, 2, 800, f); } if (f) fclose(f); }      /* the player's screen, for the picture to begin with */
    cv_cfg("double", "browser = mods\nsplash = explode\nsplash_playing = full\nbrowse_fb0 = /dev/shm/extendrr/bsfb0\n"); cv_play(3500); cv_up(); bs_hold(640); cv_play(300); CV(bs_say() && !sh_n("SPLASH shown with All mods ON"), "BS21 off: the box, no picture"); cv_play(4500);
    bs_hold(640); cv_play(200); CV(sh_n("SPLASH shown with All mods ON") == 1 && sh_n("SPLASH_FILM begins") >= 1 && !bs_say(), "BS22 on again: the short picture and no box"); cv_play(6000); CV(cv_up(), "BS23 then CDJ View");
    CV(sh_n("CRASH|SIGSEGV") == 0, "BS17 nothing crashed");
    system("grep -E 'BOTH_SHIFT|STALLED|MENU_RELEASED|SPLASH' /dev/shm/extendrr/extendrr.log | tail -30 | cut -c1-170");
    return fails != 0;
}
