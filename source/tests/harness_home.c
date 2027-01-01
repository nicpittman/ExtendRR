/* harness_home.c -- ExtendRR bench: out of every screen and back to the decks (src/mods/menu/home.c, platform/stockui.c), modes
 * `home` and `home_refused`. Uses harness_cdjview.c's and harness_shift.c's stand-ins, included before it.
 *
 * hm_key is the player's own side: which key goes to which of its screens, as its handlers have it (rr108.h, UIB_MODE_PLAY).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define HM_UI 0x1e2f67c
static volatile int hm_events, hm_keys;
static int hm_at(void) { return (int)W32(HM_UI); }
static void hm_go(int to, int menu)
{
    W32(HM_UI) = (uint32_t)to; W32(HM_UI + 0x14) = (uint32_t)menu;
    cv_screen(to == 1 ? 0 : to == 2 || to == 3 ? 1 : to == 4 ? 2 : 4, menu);
}
static void hm_key(const uint8_t *b)
{
    unsigned id = (unsigned)(b[8] | b[9] << 8), op = b[11] & 15u;
    int at = hm_at(), menu = (int)W32(HM_UI + 0x14);
    if ((id >= 0x0201 && id <= 0x020a) || (id >= 0x4206 && id <= 0x420b)) hm_keys++;
    if (id == 0x0208 && op == 2) hm_go(at == 2 ? 1 : 2, 0);
    if (id == 0x0209 && op == 0) hm_go(at == 3 ? 1 : 3, 0);
    if (id == 0x0205 && op == 0 && at != 2 && at != 3) hm_go(at == 4 ? 1 : 4, 0);
    if (id == 0x0203 && op == 0) hm_go(2, 0);
    if (id == 0x4207 && op == 0 && at == 1 && !menu) hm_go(2, 0);
    if (id == 0x4207 && op == 2 && menu) hm_go(at, 0);
    else if (id == 0x4207 && op == 2 && at == 2 && (W32(HM_UI + 0x4c) & 0xffff)) W32(HM_UI + 0x4c)--;      /* BrowseBack: up a folder, and at the top nothing */
    if (id == 0x4207 && op == 0 && at == 6) W32(HM_UI + 0x10) = 0;      /* UtilityBack: out of a list of values */
}
static int hm_set(int number, uint32_t bits) { if (number != 6 || bits != 0x100) return -42; hm_events++; hm_go(1, 0); return 0; }      /* set_flg has taken 1 off the number */
static void hm_stock(int task_ok)
{
    static const uintptr_t PAGE[] = { 0xeb000, 0x196000, 0x12e000, 0x1e29000 };
    for (unsigned i = 0; i < sizeof PAGE / sizeof *PAGE; i++) map_page(PAGE[i]);
    cv_words(0xeb0d4, 3, (const uint32_t[])UI_MODE_CODE);
    cv_words(0x1965cc, 9, (const uint32_t[])UI_TASK_HOME_CODE); if (!task_ok) W32(0x1965d8) ^= 1;
    cv_words(0x12ede0, 5, (const uint32_t[])SET_FLG_CODE);
    cv_words(0x12ede0 + 20, 4, (const uint32_t[]){ 0xe59fc004, 0xe12fff3c, 0xe8bd8008, (uint32_t)(uintptr_t)hm_set });      /* the rest of it: ours */
    __builtin___clear_cache((char *)0x12ede0, (char *)0x12ee10);
    W32(FLG_UI_EVENT) = 7;
    g_onkey_extra = hm_key; hm_go(1, 0);
}
static void hm_tap(unsigned id) { mk_key(id, 0, 0, 0); cv_play(80); mk_key(id, 0, 2, 0); cv_play(400); }
static void hm_shift_back(void) { sh_down(); hm_tap(0x4207); sh_up(); cv_play(200); }
static int hm_open(void) { return ffb_blank == FB_BLANK_UNBLANK && !cv_up() && !cv_boot(); }      /* the menu's plane has something: the list or the menu */
static int hm_decks(void) { return hm_at() == 1 && !W32(HM_UI + 0x14) && !hm_open(); }

static int home_mode(int refused)
{
    fails = 0;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); hm_stock(!refused);
    cv_cfg("off", "browser = mods\nshift_help = off\nmenu_size = small\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(6000);
    static const char *const NAME[] = { "", "", "its list", "TAG LIST", "track details" };
    char say[160];
    hm_tap(0x0208); CV(hm_open() && hm_at() == 1, "HM1 BROWSE on the PLAY screen: our list, the player stays on PLAY"); hm_tap(0x0208); CV(hm_decks(), "HM2 BROWSE again: the decks");
    for (int s = 2; s <= 4; s++) {
        hm_go(s, 0); cv_play(200); hm_shift_back(); snprintf(say, sizeof say, "HM3 SHIFT + BACK from %s: the decks, and once more changes nothing", NAME[s]);
        int once = hm_decks(); hm_shift_back(); CV(once && hm_decks() && hm_events == 0, say);
        hm_go(s, 0); cv_play(200); int n = 0; do { hm_tap(0x0208); n++; } while (!hm_decks() && n < 5);
        snprintf(say, sizeof say, "HM4 BROWSE from %s: the decks after %d", NAME[s], n); CV(n <= 2 && hm_events == 0, say);
    }
    hm_go(2, 0); cv_menu(); cv_play(400); int menu = hm_open(); hm_shift_back(); if (!menu || !hm_decks()) system("tail -12 /dev/shm/extendrr/extendrr.log | cut -c1-150 | sed 's/^/     | /'"); if (!menu || !hm_decks()) printf("     HM5: the menu was open %d; now screen %d, window %u, plane %u x %u at %d,%d, blank %d\n", menu, hm_at(), W32(HM_UI + 0x14), ffb_var.xres, ffb_var.yres, ffb_x, ffb_y, ffb_blank); CV(menu && hm_decks(), "HM5 the MODS menu over the player's list: SHIFT + BACK closes both");
    cv_menu(); cv_play(400); hm_tap(0x0208); CV(hm_open() && hm_at() == 1 && CV_LOG("MENU_CLOSED .top-row button") && CV_LOG("BRW_OPEN_KEY BROWSE"), "HM6 BROWSE with the MODS menu open: our list, not the player's");
    hm_shift_back(); CV(hm_decks(), "HM7 SHIFT + BACK: the decks");
    hm_go(1, 1); hm_tap(0x0208); CV(hm_open() && !W32(HM_UI + 0x14), "HM8 the player's menu window is closed when our list comes"); hm_tap(0x0208); CV(hm_decks(), "HM9 and then the decks");
    hm_go(2, 0); sh_down(); hm_tap(0x0209); sh_up(); cv_play(200); CV(hm_open() && hm_at() == 1, "HM10 SHIFT + TAG LIST over the player's list: Up Next over the decks"); hm_shift_back(); CV(hm_decks(), "HM11 out of it");
    cv_cfg("double", "browser = mods\nshift_help = off\n"); cv_play(2500); int k = hm_keys; hm_tap(0x4207);
    CV(cv_up() && hm_at() == 1 && hm_keys == k, "HM12 BACK alone in CDJ View: kept, the player's list does not open"); hm_shift_back(); CV(cv_boot() && hm_at() == 1, "HM13 SHIFT + BACK: the player's PLAY screen, nothing else");
    cv_cfg("off", "browser = mods\nshift_help = off\n"); cv_play(1500);
    hm_go(6, 0); k = hm_keys; hm_shift_back();
    if (refused) CV(hm_at() == 6 && hm_events == 0 && hm_keys == k + 2, "HM14 the player's code for it is another: BACK is the player's in UTILITY, nothing is called");
    else {
        CV(hm_decks() && hm_events == 1 && hm_keys == k, "HM14 SHIFT + BACK in UTILITY: by the player's own event");
        hm_go(6, 0); hm_tap(0x0208); CV(hm_open() && hm_at() == 1, "HM15 BROWSE in UTILITY: our list over the decks"); hm_tap(0x0208); CV(hm_decks(), "HM16 and the decks");
        W32(FLG_UI_EVENT) = 0; hm_go(6, 0); hm_shift_back(); CV(hm_at() == 6 && hm_events == 2, "HM17 the event is not made yet: nothing is called"); W32(FLG_UI_EVENT) = 7;
        hm_go(10, 0); k = hm_keys; hm_shift_back(); CV(hm_at() == 10 && hm_events == 2 && hm_keys == k + 2, "HM18 the player's service pages are left alone"); hm_go(1, 0);
        g_onkey_extra = NULL; hm_go(2, 0); hm_shift_back(); cv_play(900); CV(hm_at() == 1 && hm_events == 3 && CV_LOG("HOME screen 2 is still up"), "HM19 a key that did not help: 0.4 s later the event"); g_onkey_extra = hm_key;
    }
    hm_go(1, 0); cv_cfg("off", "browser = mods\nmods = off\n"); cv_play(2000); hm_shift_back(); CV(hm_at() == 2, "HM20 all mods off: SHIFT + BACK is the player's BACK, as ever"); hm_tap(0x0208); CV(hm_at() == 1 && !hm_open(), "HM21 and BROWSE the player's BROWSE");
    CV(sh_n("CRASH|SIGSEGV") == 0, "HM22 nothing crashed");
    system("grep -E 'HOME |BRW_|MENU_CLOSED' /dev/shm/extendrr/extendrr.log | tail -24 | cut -c1-160");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
