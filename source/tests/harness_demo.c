/* harness_demo.c -- ExtendRR bench: harness mode `demo` (demo mode, src/mods/demo), in the real library. Included by
 * harness.c after harness_arcade.c, whose player, decks and fake plane it uses. It has to come up, go through everything it
 * has, borrow the knob and BACK and nothing else, go where PUSH says, start by itself only when nobody is there, and
 * change no setting and no key for good.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static void dm_turn(int d) { mk_key(0x4206, 0, 4, d); cv_play(120); }
static int dm_off(int ms)                  /* the player's own screen, so long after it */
{
    cv_play(ms); int ok = cv_boot();
    if (!ok) printf("INFO the plane: %u x %u of %u at %d,%d, alpha %d, blank %d\n", ffb_var.xres, ffb_var.yres, ffb_var.yres_virtual, ffb_x, ffb_y, ffb_alpha, ffb_blank);
    return ok;
}
static int dm_count(const char *what)      /* so many lines of the log have it */
{
    char c[200]; snprintf(c, sizeof c, "exit $(grep -c -E -- '%s' /dev/shm/extendrr/extendrr.log)", what);
    return system(c) >> 8 & 255;
}
static int demo_mode(void)
{
    static uint16_t a[CV_N], b[CV_N]; int n, k;
    fails = 0;
    cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); cv_cfg("off", "instant_sample = on\npractice = off\ndemo_idle_ms = 2500\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(5500);
    CV(cv_boot() && CV_LOG("MODULE demo ") && !CV_LOG("DEMO starts"), "DM1 off: it is there and does nothing");
    CV(ar_kept(0, 0x4206) == 0 && ar_kept(0, 0x4207) == 0, "DM2 off: the knob and BACK are the player's");

    cv_cfg("off", "demo = start\n"); cv_play(1500);
    CV(cv_up() && CV_LOG("DEMO starts: asked for"), "DM3 START: it is on the screen");
    cv_snap(a); cv_play(1500); cv_snap(b); CV(vz_all(a, b) > 200, "DM4 it moves");
    n = g_onkey_calls; for (int i = 0; i < 40; i++) { dm_turn(i == 20 ? -1 : 1); if (!cv_up()) { printf("INFO gone after %d turns\n", i + 1); system("grep -E 'CDJVIEW|EXCEPTION' /dev/shm/extendrr/extendrr.log | tail -6 | cut -c1-200"); break; } }
    CV(cv_up() && g_onkey_calls == n, "DM5 the knob goes through all of it, and past the end; the player gets none of it");
    n = g_onkey_calls; mk_key(0x501d, 1, 5, 500); mk_key(0x4103, 1, 0, 0); mk_key(0x4103, 1, 2, 0); cv_play(200);
    CV(cv_up() && g_onkey_calls == n + 3, "DM6 a fader and SHIFT alone: the player's, and it goes on");
    k = ar_kept(0, 0x4207); cv_play(700);
    CV(k == 2 && cv_boot() && CV_LOG("DEMO ends: BACK"), "DM7 BACK ends it, and only that");
    CV(cv_says("demo", "off") && !CV_LOG("SETTING (view|vj_picture|cdjview_layout|practice|lizard) = "), "DM8 the switch is back at OFF, and no other setting was touched");
    CV(CV_LOG("DEMO showed [2-4][0-9] scenes") && !CV_LOG("DEMO ends: no memory"), "DM9 it had room for its pictures");

    cv_cfg("off", ""); cv_play(900); cv_cfg("off", "demo = start\n"); cv_play(1500); k = cv_up();
    CV(k && ar_kept(1, 0x4101) == 0, "DM10 PLAY in the middle of it: the player has the whole press"); CV(dm_off(700) && CV_LOG("DEMO ends: a key of"), "DM11 ... and its screen");

    cv_cfg("off", ""); cv_play(900); cv_cfg("off", "demo = start\n"); cv_play(1500); dm_turn(1); cv_play(700);
    CV(ar_kept(0, 0x4206) == 2, "DM12 PUSH on the second picture is the demo's"); cv_play(1500);
    CV(cv_up() && cv_says("view", "cdj view") && cv_says("cdjview_layout", "stacked") && CV_LOG("DEMO ends: PUSH"), "DM13 ... and CDJ View is on, as it was shown");
    CV(ar_kept(0, 0x4207) == 2 && cv_up(), "DM14 BACK is CDJ View's now: nothing of the player's opens under it"); cv_shift_back(0);

    cv_cfg("off", ""); cv_play(900); cv_cfg("off", "demo = start\n"); cv_play(1500); W32(CV_MSG_STATUS) = 201; cv_play(500);
    CV(cv_boot(), "DM15 a USB error: the player's own screen"); W32(CV_MSG_STATUS) = 0; cv_play(700); CV(cv_up(), "DM16 gone: the demo is back"); ar_kept(0, 0x4207); cv_play(900);

    n = dm_count("DEMO starts: nobody"); cv_cfg("off", "demo = when idle\ndemo_idle_ms = 2500\n");
    CV(dm_off(4500) && dm_count("DEMO starts: nobody") == n, "DM17 WHEN IDLE, a deck plays: it stays away");
    for (int d = 0; d < 2; d++) cv_stat[d][1] = 3;
    cv_play(1000); mk_key(0x4206, 0, 4, 1); CV(dm_off(1300), "DM18 both stand, but a key was used a moment ago: not yet");
    cv_play(2500); CV(cv_up() && dm_count("DEMO starts: nobody") == n + 1, "DM19 nobody there for a while: it comes");
    cv_play(1500); k = ar_kept(1, 0x4102); CV(dm_off(900) && !k, "DM20 CUE: the player has it at once");
    cv_play(4000); CV(cv_up() && dm_count("DEMO starts: nobody") == n + 2, "DM21 left alone again: it comes again");
    cv_stat[1][1] = 2; cv_play(1500); CV(cv_up(), "DM22 a deck that starts under it is shown, not refused");
    cv_cfg("off", ""); CV(dm_off(900) && !CV_LOG("EXCEPTION|DEMO_REFUSED|ARCADE_REFUSED"), "DM23 off again");
    system("grep -E 'DEMO|SETTING' /dev/shm/extendrr/extendrr.log | tail -40 | cut -c1-160 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
