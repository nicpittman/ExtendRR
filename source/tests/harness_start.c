/* harness_start.c -- ExtendRR bench: what is on the screen with nothing said in ExtendRR.txt, MENU for our menu, and the rows that open a
 * page of the player's own (src/mods/menu/screens.c, menu.c, src/platform/stockkey.c), modes `start`, `start_refused` (the player's
 * key code is another) and `start_rest` (how often the menu thread wakes, and how soon a key is seen after it has rested). Uses harness_cdjview.c's, harness_shift.c's, harness_home.c's and harness_rows.c's stand-ins, included before it.
 *
 * st_push stands for UiKey_KeyPush: it notes what was pressed; set_flg (hm_set) then does what the player's own key task does with it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static volatile int st_kind, st_held, st_downs, st_flags, st_grid = 1;
static int st_push(int kind, int down, int held, int turned, int shift) { st_kind = kind; st_downs += down; if (held) st_held = 1; return turned + shift; }
static int st_flag(int number, uint32_t bits)
{
    if (bits != SK_FLG_KEY) return hm_set(number, bits);
    st_flags++;
    if (st_kind == SK_MENU && st_held) hm_go(6, 0);
    else if (st_kind == SK_BROWSE) hm_go(hm_at() == 2 ? 1 : 2, 0);
    else if (st_kind == SK_KNOB && st_held) W32(GRID_ADJUST_ON) ^= 1;
    st_held = 0;
    return 0;
}
static int st_able(void) { return st_grid; }
/* from the word at `at`, which nobody compares, back out of the function's first push and on to ours */
static void st_far(uint32_t at, uint32_t stub, uint32_t pop, void *to)
{
    W32(at) = 0xea000000u | (((stub - at - 8) >> 2) & 0xffffffu);
    cv_words(stub, 4, (const uint32_t[]){ pop, 0xe59fc000, 0xe12fff1c, (uint32_t)(uintptr_t)to });      /* pop; ldr ip, [pc]; bx ip */
    __builtin___clear_cache((char *)(uintptr_t)at, (char *)(uintptr_t)(stub + 16));
}
static void st_stock(int ok)
{
    static const uint32_t A[][2] = SK_PRESS_CODE, B[][2] = SK_MENU_CODE, C[][2] = SK_KNOB_CODE, D[][2] = SK_GRID_CODE, E[][2] = UIB_BACK_CODE;
    static const uintptr_t PAGE[] = { 0xb8000, 0xe1000, 0xec000, 0xed000, 0x136000 };      /* the others are there: map_page() would empty them */
    for (unsigned i = 0; i < sizeof PAGE / sizeof *PAGE; i++) map_page(PAGE[i]);
#define PUT(T) for (unsigned i = 0; i < sizeof T / sizeof *T; i++) W32(T[i][0]) = T[i][1]
    PUT(A); PUT(B); PUT(C); PUT(D); PUT(E);
#undef PUT
    if (!ok) W32(0xee6c0) ^= 1;
    st_far(0xee624, 0xee700, 0xe8bd4070, (void *)st_push); st_far(0xebe3c, 0xebf00, 0xe8bd4038, (void *)st_able);
    W32(0x12ede0 + 32) = (uint32_t)(uintptr_t)st_flag; W32(GRID_ADJUST_ON) = 0;
    __builtin___clear_cache((char *)0x12ede0, (char *)0x12ee10);
}
static int st_open(const char *page) { mr_read(700); return mr.open && !strcmp(mr.page, page); }
static int st_go(const char *page, const char *label)      /* the row, PUSH; 1 = the menu went away for it */
{
    mk_open(); if (!mk_row(page, label)) return -1;
    mk_press(0x4206); cv_play(900); mr_read(300);
    int gone = !mr.open; if (!gone) mk_shut();
    return gone;
}

/* how often the menu thread has gone to sleep, from the kernel; -1 = no such thread */
static long st_sleeps(void)
{
    DIR *d = opendir("/proc/self/task"); long n = -1; char p[300], l[128];
    for (struct dirent *e; d && (e = readdir(d)); ) {
        int mine = 0; long v = -1; snprintf(p, sizeof p, "/proc/self/task/%s/status", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        while (fgets(l, sizeof l, f)) { mine |= !strncmp(l, "Name:\txrr-menu", 14); if (!strncmp(l, "voluntary_ctxt_switches:", 24)) v = atol(l + 24); }
        fclose(f); if (mine) n = v;
    }
    if (d) closedir(d);
    return n;
}
static long st_rate(int ms) { long a = st_sleeps(), t = hms(); cv_play(ms); long b = st_sleeps(); t = hms() - t; return a < 0 || b < 0 || t <= 0 ? -1 : (b - a) * 1000 / t; }
/* ms from the key to the menu's own line in the log, which says when it was there; shut again */
static long st_opens(void)
{
    char l[32] = ""; long t = hms();
    mk_key(0x4310, 1, 0, 0); mk_key(0x020a, 0, 0, 0); mk_key(0x020a, 0, 2, 0); mk_key(0x4310, 1, 2, 0);
    cv_play(700);
    FILE *f = popen("grep MENU_OPEN /dev/shm/extendrr/extendrr.log | tail -1", "r"); if (f) { if (!fgets(l, sizeof l, f)) l[0] = 0; pclose(f); }
    return atol(l) - t;
}
static int start_rest_mode(void)
{
    cv_play(4000); long idle = st_rate(4000);
    long worst = 0, open = -1, sum = 0, quick = 0;
    for (int i = 0; i < 6; i++) {
        cv_play(2800); long t = st_opens(); if (t > worst) worst = t;
        sum += t; if (!i) open = st_rate(1500);
        mk_shut(); cv_play(200); quick += st_opens(); mk_shut();
    }
    cv_play(2600); long again = st_rate(3000);
    for (int i = 0; i < 40; i++) { mk_key(0x501d, 1, 5, 300 + i); usleep(20000); }
    long fader = st_rate(1500);
    printf("     sleeps a second: nothing open %ld, menu open %ld, after it %ld, a fader moved %ld; from the key to the menu: %ld ms after a rest (%ld at most), %ld ms when awake\n", idle, open, again, fader, sum / 6, worst, quick / 6);
    CV(idle > 0 && idle <= 30, "SR1 nothing of ours is up: the menu thread wakes at most 30 times a second");
    CV(open > idle * 3 / 2, "SR2 the menu is open: as often as ever");
    CV(again > 0 && again <= 30 && fader <= 30, "SR3 closed again, and with a fader moving: it rests");
    CV(sum >= 0 && worst < 1000 && sum / 6 < quick / 6 + 60, "SR4 a key after a rest is seen at once");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}

static int start_mode(const char *how)
{
    int refused = !strcmp(how, "_refused");
    char t[600]; int n0, bad = refused;
    fails = 0; mk_alone = 1;
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); hm_stock(1); st_stock(!refused);
    snprintf(t, sizeof t, "# as shipped, without a word on view =, menu_size or screen_keys\nrrfx = on\nwave = on\nwave_overview = off\nwave_media = /dev/shm/extendrr/cmedia\n"
             "browse = on\nbrowse_media = /dev/shm/extendrr/cmedia\nmenu_fb = " FAKEFB1 "\nshift_help = off\nmenu_style = professional\n");
    SETCFG(t);
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    if (!strcmp(how, "_rest")) return start_rest_mode();
    cv_play(6500); CV(cv_up(), "ST1 nothing said in ExtendRR.txt: CDJ View is up by itself");
    n0 = g_onkey_calls; hm_tap(0x020a);
    CV(st_open("MODS") && cv_up() && g_onkey_calls == n0, "ST2 MENU: our menu, over the whole screen, and the player hears nothing of the key");
    hm_tap(0x020a); mr_read(700); cv_play(600); CV(!mr.open && cv_up() && g_onkey_calls == n0, "ST3 MENU again: CDJ View");
    mk_key(0x020a, 0, 0, 0); cv_play(900); mk_key(0x020a, 0, 2, 0); cv_play(300);
    CV(st_open("Player settings") && g_onkey_calls == n0, "ST4 MENU held: Player settings"); mk_shut();

    int gone = st_go("Player settings", "UTILITY");
    if (bad) CV(gone == 0 && hm_at() == 1 && !st_flags && !st_downs && CV_LOG("STOCKKEY_REFUSED"), "ST5 the player's key code is another: the row does nothing, the menu stays, nothing is called");
    else {
        CV(gone == 1 && hm_at() == 6 && st_flags == 1 && st_downs == 1 && !cv_up(), "ST5 UTILITY: the player's own page, ours is out of the way");
        n0 = g_onkey_calls; hm_tap(0x020a); int his = g_onkey_calls - n0; hm_go(1, 0); cv_play(1500);
        CV(his == 2 && cv_up() && st_open("Player settings") && !strcmp(mr.row, "UTILITY"), "ST6 MENU there is the player's; left, CDJ View and our menu are back, on that row"); mk_shut();
        CV(st_go("Player settings", "Stock song list") == 1 && hm_at() == 2 && !cv_up(), "ST7 the player's song list"); hm_tap(0x0208); cv_play(1500);
        CV(hm_at() == 1 && cv_up() && st_open("Player settings"), "ST8 BROWSE there: CDJ View and our menu are back"); mk_shut();
        CV(st_go("Decks", "Grid adjust") == 1 && W32(GRID_ADJUST_ON) == 1 && !cv_up(), "ST9 GRID ADJUST: on, and CDJ View makes room for it"); W32(GRID_ADJUST_ON) = 0; cv_play(1500);
        CV(cv_up() && st_open("Decks"), "ST10 it is off again: CDJ View and our menu are back"); mk_shut();
        cv_play(1000); n0 = g_onkey_calls; mk_key(0x4206, 0, 0, 0); cv_play(1500); { int held = W32(GRID_ADJUST_ON) == 1 && !cv_up(); mk_key(0x4206, 0, 2, 0); cv_play(300); int once = W32(GRID_ADJUST_ON) == 1, quiet = g_onkey_calls == n0; W32(GRID_ADJUST_ON) = 0; cv_play(1500);
          CV(held && once && quiet && cv_up() && CV_LOG("CDJVIEW_GRID the knob was held"), "ST10b PUSH held in CDJ View: GRID ADJUST by itself, once, and CDJ View is back after it"); }
        /* BACK (25 December, on a unit: twice in UTILITY, and nothing happened) */
        for (int rule = 1; rule >= 0; rule--) {
            const char *w = rule ? "" : ", the key rule off"; SETKEY("screen_keys", rule ? "extendrr" : "stock"); mk_alone = rule; cv_play(1500);
            W32(HM_UI + 0x10) = 0; int in = st_go("Player settings", "UTILITY") == 1 && hm_at() == 6; W32(HM_UI + 0x10) = 1; cv_play(200);
            n0 = g_onkey_calls; hm_tap(0x4207); cv_play(600); int up = hm_at() == 6 && W32(HM_UI + 0x10) == 0 && g_onkey_calls == n0 + 2 && !hm_open(); hm_tap(0x4207); cv_play(1200);
            snprintf(t, sizeof t, "ST16 UTILITY%s: BACK leaves the list of values, once more and our menu is there, on that row", w);
            CV(in && up && hm_at() == 1 && cv_up() && st_open("Player settings") && !strcmp(mr.row, "UTILITY"), t); mk_shut();
            W32(HM_UI + 0x4c) = 1; in = st_go("Player settings", "Stock song list") == 1 && hm_at() == 2; cv_play(200);
            hm_tap(0x4207); cv_play(600); up = hm_at() == 2 && !(W32(HM_UI + 0x4c) & 0xffff) && !hm_open(); hm_tap(0x4207); cv_play(1200);
            snprintf(t, sizeof t, "ST17 the player's song list%s: BACK goes up a folder, at the top it is our menu, on that row", w);
            CV(in && up && hm_at() == 1 && cv_up() && st_open("Player settings") && !strcmp(mr.row, "Stock song list"), t); mk_shut();
            in = st_go("Decks", "Grid adjust") == 1 && W32(GRID_ADJUST_ON) == 1; cv_play(200); hm_tap(0x4207); cv_play(1200);
            snprintf(t, sizeof t, "ST18 GRID ADJUST%s: BACK switches it off, and our menu is there", w); CV(in && !W32(GRID_ADJUST_ON) && hm_at() == 1 && cv_up() && st_open("Decks"), t); mk_shut();
        }
        SETKEY("screen_keys", "extendrr"); mk_alone = 1; cv_play(1500); sh_down(); hm_tap(0x0208); sh_up(); cv_play(400); W32(HM_UI + 0x4c) = 0; int there = hm_at() == 2; hm_tap(0x4207); cv_play(900);
        CV(there && hm_at() == 2 && !hm_open(), "ST19 opened from the decks (SHIFT + BROWSE): BACK at the top does nothing, as in stock"); hm_tap(0x0208); cv_play(900);
        st_grid = 0; int f = st_flags; CV(st_go("Decks", "Grid adjust") == 0 && st_flags == f, "ST11 no song with a grid: the row says so, nothing is pressed"); cv_play(600);
    }
    mk_choose("MODS", "All screens", 0); mk_shut(); mk_alone = 0; cv_play(1500); n0 = g_onkey_calls; hm_tap(0x020a); mr_read(300);
    CV(cv_boot() && !mr.open && g_onkey_calls == n0 + 2, "ST12 All screens STOCK: the player's PLAY screen, and MENU is the player's");
    mk_choose("MODS", "All screens", 0); mk_alone = 1; mk_shut(); mk_alone = 0; cv_play(1500); CV(cv_up(), "ST13 All screens ExtendRR: CDJ View again");
    cv_cfg("off", "start = stock\nmenu_style = professional\n"); cv_play(2000); CV(cv_boot(), "ST14 start = stock: nothing of ours is up");
    CV(sh_n("CRASH|SIGSEGV") == 0, "ST15 nothing crashed");
    system("grep -E 'SCREENS|MENU_VISIT|MENU_CLOSED|MENU_OPEN|STOCKKEY' /dev/shm/extendrr/extendrr.log | tail -30 | cut -c1-160");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
