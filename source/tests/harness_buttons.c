/* harness_buttons.c -- ExtendRR bench: the page "Buttons" of the menu (src/mods/menu/buttons.c), mode `buttons`: More > Buttons lists every
 * button, PUSH goes to its setting, BACK comes back to it, SHIFT + BACK is out. Uses the stand-ins of harness_keyrule.c, included before it.
 * What each button does is in studio/tests/sim-rules.test.js.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int buttons_mode(void)
{
    char was[32]; int n = 0, same = 0, back;
    fails = 0; mk_alone = 1;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); hm_stock(1); st_stock(1);
    cv_cfg("stacked", "browser = mods\nscreen_keys = extendrr\nshift_help = off\nfx_page = on\nmenu_style = professional\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(6500); CV(cv_up(), "BN1 CDJ View is up");
    mk_open(); CV(mr.open && mk_row("More", "Buttons"), "BN2 Help has the row Buttons"); mk_press(0x4206); CV(!strcmp(mr.page, "Buttons"), "BN3 PUSH opens the page");
    for (int i = 0; i < 120 && strcmp(mr.row, "SHIFT + COLOR FX"); i++) { mk_key(0x4206, 1, 4, 1); cv_play(60); mr_read(60); }      /* not mk_walk: two beside each other may have the same name */
    CV(!strcmp(mr.row, "SHIFT + COLOR FX"), "BN4 SHIFT + COLOR FX is in the list"); mk_press(0x4206);
    CV(!strcmp(mr.page, "FX page settings") && !strcmp(mr.row, "FX page"), "BN5 PUSH: on the row of its setting"); mk_press(0x4207);
    CV(!strcmp(mr.page, "Buttons") && !strcmp(mr.row, "SHIFT + COLOR FX"), "BN6 BACK: on that button again");
    for (; n < 120; n++) {
        snprintf(was, sizeof was, "%s", mr.row); mk_key(0x4206, 1, 4, 1);
        for (int t = 0; t < 30 && !strcmp(was, mr.row); t++) mr_read(10);
        same = strcmp(was, mr.row) ? 0 : same + 1;      /* two buttons beside each other may have the same name, on two screens */
        if (same == 4) break;
    }
    CV(n > 25 && n < 120, "BN7 TURN goes down to the end and stops there"); mk_press(0x4207); back = !strcmp(mr.page, "Help") && !strcmp(mr.row, "Buttons"); CV(back, "BN8 BACK: one step, on the row it came from");
    mk_press(0x4206); hm_shift_back(); cv_play(900); mr_read(300); CV(!mr.open && cv_up(), "BN9 SHIFT + BACK: out, CDJ View is there");
    CV(sh_n("CRASH|SIGSEGV") == 0, "BN10 nothing crashed");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
