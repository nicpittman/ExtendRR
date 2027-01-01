/* harness_tips.c -- ExtendRR bench: the line of a screen, the sheet of SHIFT that speaks of it, and a word at the right moment
 * (src/mods/tips), modes `tips` and `tips_refused`. Uses harness_cdjview.c's and harness_shift.c's stand-ins, included before it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int tipm_line(void) { return ffb_blank == FB_BLANK_UNBLANK && ffb_var.xres <= 480 && ffb_var.yres <= 32; }        /* a small box is up */
static int tipm_wait(int ms) { for (int t = 0; t < ms; t += 120) { if (tipm_line()) return 1; cv_play(120); } return tipm_line(); }
static void tipm_plays(int d, int on) { *(d ? &jf_play2 : &jf_play) = on; cv_stat[d][1] = on ? 2 : 4; }        /* the deck, and what the player's own screen says of it */
static void tipm_to(int screen) { cv_screen(1, 0); cv_play(900); cv_screen(screen, 0); }          /* away, and back: it opens */

static int tips_mode(const char *mode)
{
    fails = 0;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    if (!strcmp(mode, "tips_refused")) {
        W32(0x4771d4) = 0x2ee001;                                  /* another one already has the player's key function: no menu then */
        SETCFG("rrfx = on\nbrowse = off\ntips = on\nmenu_fb = " FAKEFB1 "\n");
        if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
        tipm_plays(1, 0); cv_play(6000);
        CV(CV_LOG("MODULE menu REFUSED") && CV_LOG("TIPS_REFUSED the menu does not run") && CV_LOG("MODULE tips REFUSED"), "TPR1 the menu is refused, so the tips are too, and the log says why");
        CV(CV_LOG("CORE_READY") && CV_LOG("MODULE rrfx ON") && cv_boot() && sh_n("TIPS line|SHIFT_SHEET|CRASH|SIGSEGV") == 0, "TPR2 the others run, and nothing is shown");
        goto done;
    }
    cv_cfg("off", "tips = on\nshift_help = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000); tipm_to(0);
    CV(!tipm_wait(3000) && cv_boot() && sh_n("TIPS line") == 0, "TP1 two decks are heard: no line");
    tipm_plays(1, 0); cv_play(400); tipm_to(0);
    CV(tipm_wait(2500) && ffb_y == 142 && ffb_x >= 286 && ffb_x + (int)ffb_var.xres <= 668 && ffb_var.yres == 18, "TP2 one deck plays, the PLAY screen opens: the line, right of the playhead between the waveforms");
    printf("INFO at %d,%d %ux%u\n", ffb_x, ffb_y, ffb_var.xres, ffb_var.yres);
    int n0 = g_onkey_calls; cv_play(3000); int up = tipm_line(); cv_play(2500);
    CV(up && cv_boot(), "TP3 it stays a while and goes by itself, the plane is as the player had it");
    tipm_to(0); up = tipm_wait(2500); mk_key(0x4101, 1, 0, 0); mk_key(0x4101, 1, 2, 0); for (int t = 0; t < 2000 && !cv_boot(); t += 100) cv_play(100);      /* beside other tests it takes longer than alone */
    CV(up && cv_boot() && g_onkey_calls == n0 + 2, "TP4 the second time it goes with the first press, and the player has that press");
    tipm_to(0); CV(!tipm_wait(3000) && sh_n("TIPS line: PLAY SCREEN") == 2, "TP5 not a third time");
    n0 = g_onkey_calls; sh_down(); cv_play(1000); up = !cv_boot(); int wide = (int)ffb_var.xres; sh_up(); cv_play(400);
    printf("INFO sheet up %d, %d wide, away %d, lines %d, no room %d, keys %d\n", up, wide, cv_boot(), sh_n("SHIFT_SHEET [0-9]+ keys$"), sh_n("SHIFT_NO_ROOM"), g_onkey_calls - n0);
    CV(up && wide == 784 && cv_boot() && sh_n("SHIFT_SHEET [0-9]+ keys$") == 1 && sh_n("SHIFT_NO_ROOM") == 0 && g_onkey_calls == n0 + 2, "TP6 SHIFT held: the sheet of this screen, gone when it is let go");

    /* over a view: it is put into the picture, at its foot */
    static uint16_t a[CV_N], b[CV_N];
    tipm_plays(0, 0); cv_cfg("stacked", "tips = on\nshift_help = on\n");
    for (int i = 0; i < 40 && sh_n("TIPS line: CDJ VIEW, STACKED") == 0; i++) cv_play(100);
    cv_play(900); up = cv_up(); cv_snap(a); cv_play(6000); cv_snap(b);
    printf("INFO %d pixels in the foot, %d outside\n", cv_differ(a, b, 376, 458, 424, 22, 1), cv_differ(a, b, 0, 458, 800, 22, 0));
    CV(up && cv_differ(a, b, 376, 458, 424, 22, 1) > 300 && cv_differ(a, b, 0, 458, 800, 22, 0) == 0, "TP7 CDJ View: the line stands in its foot and nowhere else, then it is gone");
    cv_back(); cv_play(700); cv_snap(a); cv_play(6000); cv_snap(b);
    CV(cv_up() && cv_differ(a, b, 376, 458, 424, 22, 1) > 300 && cv_differ(a, b, 0, 458, 800, 22, 0) == 0, "TP8 BACK alone in a view: how to leave it");
    cv_snap(a); cv_cfg("stacked", "tips = off\nshift_help = on\n"); cv_play(1200); cv_back(); cv_play(6500); cv_snap(b);
    CV(CV_LOG("TIPS off") && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "TP9 switched off while it runs: the same picture, no line");
    cv_cfg("off", "tips = off\n"); cv_play(1500); tipm_to(0); CV(!tipm_wait(3000) && cv_boot(), "TP10 and none on the PLAY screen");
    CV(sh_n("TIPS line") <= 4 && sh_n("CRASH|SIGSEGV") == 0, "TP11 nothing is left over, the log has a few lines of it");
done:
    system("grep -E 'TIPS|SHIFT_' /dev/shm/extendrr/extendrr.log | tail -20 | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
