/* harness_setups.c -- ExtendRR bench: the profiles (src/mods/setups) in the built library, mode `setups`: while two decks play a push
 * only asks, CLUB locks the settings, the files go to the stick with ExtendRR.txt, damaged ones are read, and the way out of STOCK. Included by harness.c after
 * harness_keyrule.c. The rules one by one: tests/host_setups_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define SX_STICK "/dev/shm/extendrr/cmedia/usb1/sda"
#define SX(...) ({ char c_[600]; snprintf(c_, sizeof c_, __VA_ARGS__); system(c_) == 0; })
static int sx_row(const char *row) { if (!mr.open) mk_open(); int ok = mk_row("Profiles", row); cv_play(200); return ok; }
#define sx_wait(pat, n) ({ for (int i_ = 0; i_ < 30 && LIVECOUNT(pat) < (n); i_++) cv_play(100); LIVECOUNT(pat); })      /* until the log has it that often */
static int setups_mode(void)
{
    fails = 0; int n;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); hm_stock(1); st_stock(1);
    SX("echo 'rrfx = on' > " SX_STICK "/ExtendRR.txt; cp " SX_STICK "/ExtendRR.txt ./sx_cfg");
    cv_cfg("stacked", "cdjview_meter = slide\ncdjview_key = off\ntempo_guard = 45\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4500); CV(cv_up(), "SX1 CDJ View is up, both decks play");
    CV(sx_row("CLUB") && LIVECOUNT("PROFILES AT START: [0-9]+ settings") == 1 && sx_wait(" PROFILE ", 1) == 0, "SX2 the page is there; no stick has a profile, and nothing is said about it");
    n = LIVECOUNT("SETTING "); mk_push(); cv_play(1500); CV(LIVECOUNT("SETTING ") == n, "SX3 one push while they play: it asks, nothing is set");
    mk_push(); CV(sx_wait("PROFILE CLUB set: [0-9]+ settings changed, 0 could not be", 1) == 1 && cv_says("club_lock", "locked") && cv_says("cdjview_key", "on") && LIVECOUNT("SETTING tempo_guard") == 0, "SX4 the second push sets all of it but what cannot run here (slider guard), and the menu is locked");
    cv_play(500); CV(cv_up() || mr.open, "SX5 the screen goes on");
    n = LIVECOUNT("SETTING "); sx_row("MINIMAL"); mk_push(); mk_push(); cv_play(300); CV(LIVECOUNT("SETTING ") == n && LIVECOUNT("MENU_LOCKED Profiles") == 2, "SX6 another one: the settings are locked");
    sx_row("Undo last profile"); mk_push(); mk_push(); CV(sx_wait("PROFILE CLUB taken back: [0-9]+ settings as before, 0 could not be", 1) == 1 && cv_says("club_lock", "open") && cv_says("cdjview_key", "off"), "SX7 back: open, and what ExtendRR.txt says is there again");
    /* STOCK, and out of it with the keys that are left */
    sx_row("STOCK"); mk_push(); mk_push(); CV(sx_wait("PROFILE STOCK set: [0-9]+ settings changed, 0 could not be", 1) == 1 && cv_says("view", "player") && !cv_says("screen_keys", "extendrr") && !cv_says("club_lock", "locked"), "SX15 STOCK: the stock screens and keys, nothing is locked");
    mk_shut(); cv_play(2500); CV(!cv_up() && !mr.open && cv_says("view", "player"), "SX16 the menu is closed: the stock screen, and it stays");
    mk_open(); CV(mr.open, "SX17 SHIFT + MENU opens this menu");
    sx_row("DEFAULT"); mk_push(); mk_push(); cv_play(1500); CV(sx_wait("PROFILE DEFAULT set: [0-9]+ settings changed, 0 could not be", 1) == 1 && cv_says("view", "cdj view") && cv_says("cdjview_key", "off"), "SX18 DEFAULT: as at the start");
    mk_shut(); cv_play(1500); CV(cv_up(), "SX19 and CDJ View is there again");
    /* the files */
#define SX_DIR SX_STICK "/ExtendRR_PROFILES"
    sx_row("Save as new profile"); mk_push(); mk_turn(1); cv_play(200); mk_push(); CV(sx_wait("PROFILE saved", 1) == 1 && SX("grep -qx 'cdjview_key = off' '" SX_DIR "/HOUSE PARTY.txt' && test $(ls " SX_DIR " | wc -l) -eq 1"), "SX8 saved on the stick under its name, one file and nothing beside it");
    CV(SX("cmp -s ./sx_cfg " SX_STICK "/ExtendRR.txt"), "SX9 ExtendRR.txt on it is as it was");
    n = thread_named("xrr-setups"); CV(!n, "SX10 the thread that wrote is gone");
    SX("printf 'cdjview_key = on\\nnonsense\\nclub_lock = maybe\\n\\001\\002\\003 = \\377\\nautomix = on\\n' > " SX_DIR "/BAR.txt; head -c 20000 /dev/urandom >> " SX_DIR "/BAR.txt; echo x > " SX_DIR "/._BAR.txt; mkdir " SX_DIR "/x.txt");
    mk_shut(); CV(sx_row("BAR") && sx_wait("PROFILES of the stick: 2 read, 0 more there", 1) >= 1, "SX11 a damaged file from a computer is in the list, a hidden one and a folder are not");
    mk_push(); mk_push(); CV(sx_wait("PROFILE OF YOUR OWN set: 1 settings changed, 0 could not be", 1) == 1 && cv_says("cdjview_key", "on") && !cv_says("automix", "on") && !cv_says("club_lock", "maybe"), "SX12 what is known in it is set, and that is all");
    sx_row("Edit a profile"); mk_push(); mk_push(); mk_turn(1); mk_push(); mk_turn(1); mk_push(); mk_push(); CV(sx_wait("PROFILE renamed", 1) == 1 && SX("cd " SX_DIR " && test -s FESTIVAL.txt && test ! -e BAR.txt && test -s 'HOUSE PARTY.txt'"), "SX20 BAR gets another name, and the other one stays");
    sx_wait("PROFILES of the stick: 2 read, 0 more there", 2); cv_play(300);      /* the page goes back to its first level by itself */
    SX("rm " SX_STICK "/ExtendRR.txt"); sx_row("Save as new profile"); mk_push(); mk_turn(1); cv_play(200); mk_push(); CV(sx_wait("PROFILE nothing written: no stick", 1) >= 1 && LIVECOUNT("PROFILE saved") == 1, "SX13 no stick with ExtendRR.txt any more: not saved, and it says why");
    for (int i = 0; i < 40; i++) { mk_shut(); sx_row(i & 1 ? "CLUB" : "DEFAULT"); } cv_play(500);
    CV(sh_n("CRASH|SIGSEGV") == 0 && !thread_named("xrr-setups"), "SX14 opened and closed 40 times: nothing crashed, no thread is left");
    if (fails) SX("grep -E 'PROFILE|MENU_LOCKED|REFUSED|SAFETY' /dev/shm/extendrr/extendrr.log | tail -70 | cut -c1-200 | sed 's/^/     /'; ls -la " SX_STICK " " SX_STICK "/ExtendRR_PROFILES");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
