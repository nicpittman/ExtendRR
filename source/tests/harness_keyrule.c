/* harness_keyrule.c -- ExtendRR bench: the key rule (src/mods/menu/keyrule.c), mode `keyrule`: MENU, BROWSE, TAG LIST and INFO alone
 * are ours, with SHIFT the player's, whose pages keep their keys until they are left. Uses the stand-ins of harness_home.c (hm_key: the
 * player's side) and harness_start.c, included before it. All orders of keys are in studio/tests/sim-keyrule.test.js.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static void kr_shift(unsigned id) { sh_down(); hm_tap(id); sh_up(); cv_play(300); }
static int keyrule_mode(void)
{
    static const struct { unsigned id; int page; const char *name; } K[] = { { 0x0208, 2, "BROWSE" }, { 0x0209, 3, "TAG LIST" }, { 0x0205, 4, "INFO" } };
    char t[128]; int n;
    fails = 0; mk_alone = 1;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); hm_stock(1); st_stock(1);
    cv_cfg("stacked", "browser = mods\nscreen_keys = extendrr\nshift_help = off\nmenu_style = professional\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(6500); CV(cv_up() && CV_LOG("KEY_RULE MENU, BROWSE, TAG LIST, INFO: alone ExtendRR, with SHIFT stock"), "KR1 CDJ View is up, the rule holds");
    n = g_onkey_calls; hm_tap(0x020a); CV(st_open("MODS") && g_onkey_calls == n, "KR2 MENU: our menu, nothing for the player");
    kr_shift(0x020a); mr_read(300); CV(!mr.open && g_onkey_calls == n + 4 && CV_LOG("MENU_KEY SHIFT . MENU: stock"), "KR3 SHIFT + MENU over it: the press and its end are the player's, ours goes");
    cv_play(2500); CV(cv_up() && CV_LOG("VISIT over"), "KR4 no page of the player's came: over by itself, CDJ View is there");
    n = g_onkey_calls; hm_tap(0x0208); int ours = hm_open() && hm_at() == 1; hm_tap(0x0208); cv_play(600);
    CV(ours && cv_up() && g_onkey_calls == n, "KR5 BROWSE: our list, and once more the decks");
    hm_tap(0x0209); ours = hm_open() && hm_at() == 1; hm_tap(0x0209); cv_play(600); CV(ours && cv_up() && g_onkey_calls == n, "KR6 TAG LIST: Up Next, and once more the decks");
    hm_tap(0x0205); cv_play(300); CV(hm_at() == 1 && g_onkey_calls == n, "KR7 INFO: never the player's page"); hm_tap(0x0205); cv_play(300);
    for (unsigned i = 0; i < 3; i++) {
        kr_shift(K[i].id); cv_play(400); int up = hm_at() == K[i].page && !cv_up() && !hm_open(); n = g_onkey_calls;
        hm_tap(0x020a); int his = g_onkey_calls == n + 2 && !hm_open(); hm_tap(K[i].id); cv_play(900);
        snprintf(t, sizeof t, "KR%d SHIFT + %s: the player's page, MENU is the player's there, and %s alone leaves it", 8 + (int)i, K[i].name, K[i].name);
        CV(up && his && hm_at() == 1 && cv_up() && !hm_open(), t);
    }
    hm_tap(0x0208); kr_shift(0x0208); cv_play(500); int his = hm_at() == 2 && !hm_open(); hm_tap(0x0208); cv_play(900);
    CV(his && hm_at() == 1 && hm_open(), "KR11 from our list: the player's, and left it is our list again"); hm_tap(0x0208); cv_play(500);
    kr_shift(0x0208); cv_play(300); hm_shift_back(); cv_play(900); CV(hm_decks(), "KR12 SHIFT + BACK in the player's list: the decks");
    /* one screen on STOCK (Menu > Screens): its button alone is the player's, with SHIFT ours; the other buttons stay as they were */
    static const struct { unsigned id; int page; const char *key, *name; } ONE[] = { { 0x0208, 2, "browser", "BROWSE" }, { 0x0209, 3, "tag_list", "TAG LIST" }, { 0x0205, 4, "info_screen", "INFO" } };
    for (unsigned i = 0; i < 3; i++) {
        SETKEY(ONE[i].key, "stock"); cv_play(1500);
        hm_tap(ONE[i].id); cv_play(400); int up = hm_at() == ONE[i].page && !hm_open(); hm_tap(ONE[i].id); cv_play(900); up &= hm_at() == 1 && cv_up();
        n = g_onkey_calls; kr_shift(ONE[i].id); cv_play(400); int mine = hm_at() == 1 && (i == 2 || hm_open()); if (hm_open()) hm_tap(0x0208); else kr_shift(ONE[i].id);
        cv_play(900);
        SETKEY(ONE[i].key, i ? "extendrr" : "mods"); cv_play(1500);
        snprintf(t, sizeof t, "KR%d %s on STOCK: alone the player's page (%d), SHIFT + %s ours (%d)", 14 + (int)i, ONE[i].name, up, ONE[i].name, mine);
        CV(up && mine, t); if (hm_at() != 1 || hm_open()) { hm_shift_back(); cv_play(900); }      /* on the decks it would switch CDJ View off */
    }
    SETKEY("menu_screen", "stock"); cv_play(1500); n = g_onkey_calls; hm_tap(0x020a); mr_read(300); his = !mr.open && g_onkey_calls == n + 2; cv_play(3000);
    kr_shift(0x020a); mr_read(300); CV(his && mr.open, "KR17 MENU on STOCK: alone the player's menu, SHIFT + MENU ours");
    SETKEY("menu_screen", "extendrr"); cv_play(1500);
    CV(sh_n("CRASH|SIGSEGV") == 0, "KR13 nothing crashed");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
