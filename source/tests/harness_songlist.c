/* harness_songlist.c -- ExtendRR bench: harness modes `songlist`, `songlist_early` and `songlist_refused` (the song list's search, its jump, the LIST
 * MENU, the player's keys in it and the way to the player's own list). Included by harness.c after harness_mixes.c, whose stick it uses.
 *
 * What is found, the places and the drawing are host tests (host_songlist_test.c). Here the ARM library itself, with the keys as the
 * player's key thread brings them: which of them the player still gets, and what the list does with a tap and with a hold.
 * songlist_refused: one word of the player's key code is another one: its list cannot be opened, all the rest works.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int sl_push[8][5], sl_pushes, sl_flags;   /* what the player's own functions were asked */
static int sl_key_push(int kind, int down, int held, int turned, int shift) { if (sl_pushes < 8) { int *p = sl_push[sl_pushes++]; p[0] = kind; p[1] = down; p[2] = held; p[3] = turned; p[4] = shift; } return 0; }
static int sl_set_flag(int number, uint32_t bits) { sl_flags += number == 5 && bits == SK_FLG_KEY; return 0; }
static void sl_jump(uint32_t at, void *fn) { W32(at) = 0xe51ff004; W32(at + 4) = (uint32_t)(uintptr_t)fn; __builtin___clear_cache((char *)(uintptr_t)at, (char *)(uintptr_t)at + 8); }      /* ldr pc, [pc, #-4] */
static void sl_hold(unsigned id, int ms) { mk_key(id, 0, 0, 0); usleep(330000); mk_key(id, 0, 1, 0); usleep((useconds_t)(ms - 330) * 1000); mk_key(id, 0, 3, 0); usleep(200000); }      /* as the player: down, long, up after long */
static int sl_shows(void) { struct stat st; return stat("/dev/shm/extendrr/menu.raw", &st) == 0 && st.st_size == 800 * 310 * 2; }

static int songlist_mode(const char *mode)
{
    const int refused = !strcmp(mode, "songlist_refused"), early = !strcmp(mode, "songlist_early");
    static const uintptr_t P[] = { 0x1e2a000, 0x1e2f000, 0x1e29000, 0x138000, 0xee000, 0xb8000, 0x12e000, 0xeb000, UI_BROWSE & ~0xfffu };
    static const uint32_t KEYS[][2] = SK_PRESS_CODE, MODE[] = UI_MODE_CODE;
    for (unsigned i = 0; i < sizeof P / sizeof *P; i++) up_page(P[i]);
    for (unsigned i = 0; i < sizeof KEYS / sizeof *KEYS; i++) W32(KEYS[i][0]) = KEYS[i][1];
    for (unsigned i = 0; i < 3; i++) W32(A_UI_MODE + 4 * i) = MODE[i];
    if (refused) W32(0x000ee684u) = 0xe59c300cu;
    W32(FLG_UI_EVENT) = 5; W32(UI_BROWSE) = early ? 2 : 1; W32(UI_BROWSE + UIB_MENU) = 0;      /* early: its own list is up before we are there */
    static const uint32_t code[] = { 0xe92d41f0, 0xe1a04000, 0xe24dd048, 0xe1a00001, 0xe59f3020, 0xe5834000, 0xe5832008, 0xe5901000, 0xe583100c, 0xe5901004, 0xe5831010,
                                     0xe28dd048, 0xe3a00001, 0xe8bd81f0, 0x00138f00 };       /* load by id: deck, mode and music_id at 0x138f00 */
    memcpy((void *)0x138ae4, code, sizeof code); __builtin___clear_cache((char *)0x138ae4, (char *)0x138ae4 + sizeof code);
    volatile uint32_t *got = (volatile uint32_t *)0x138f00; got[0] = 0xffffffffu;
    system("rm -rf " MX_MEDIA "; mkdir -p " MX_DIR "/PIONEER/rekordbox"); mx_pdb(MX_N);
    mx_deck(0, 0, 0, 0, 6, 1); mx_deck(1, 0, 0, 0, 10, 1);
    SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nmenu_style = professional\nbrowse_settle_ms = 300\nbrowse_media = " MX_MEDIA "\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
    if (early) SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nscreen_keys = extendrr\nmenu_style = professional\nbrowse_settle_ms = 9000\nbrowse_media = " MX_MEDIA "\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    if (early) {                                     /* a stick that is still being read, and BROWSE was pressed before the start */
        for (int i = 0; i < 20 && !sl_shows(); i++) usleep(200000);
        const int was = g_onkey_calls;
        MCHECK(mx_log("BRW_FIRST") && mx_log("BRW_OPEN level 0") && sl_shows() && mx_quiet("open rc=0, tracks"), "SL30 the player's own list was up, the stick is not read yet: ours takes its place");
        system("cp /dev/shm/extendrr/menu.raw ./songlist_loading.raw");
        for (int i = 0; i < 3; i++) mx_press(0x4206, 0);
        mk_turn(1); MCHECK(mx_quiet("BRW_STOCK") && mx_quiet("BRW_CLOSED") && g_onkey_calls == was, "SL31 PUSH and the knob: the page stays, the player's list does not come");
        for (int i = 0; i < 30 && !mx_log("BRW_VIEW level=1 src=2"); i++) usleep(500000);
        MCHECK(mx_log("open rc=0, tracks 11 \\(rc=0\\)") && mx_log("BRW_VIEW level=1 src=2") && mx_quiet("BRW_STOCK"), "SL32 it is read: its songs, by themselves");
        mx_mark(); mx_press(0x4206, 0); MCHECK(mx_log("BRW_VIEW level=3 src=2 cat=0 n=11"), "SL33 and works as always");
        return mx_result();
    }
    MCHECK(mx_log("open rc=0, tracks 11 \\(rc=0\\)"), "SL1 the stick is read: 11 tracks");
    usleep(500000);

    int oc = g_onkey_calls;
    mk_key(0x020a, 0, 0, 0); mk_key(0x020a, 0, 2, 0); mk_key(0x0203, 0, 0, 0); mk_key(0x0203, 0, 2, 0); mk_key(0x4206, 0, 0, 0); mk_key(0x4206, 0, 2, 0); usleep(150000);
    MCHECK(g_onkey_calls == oc + 6, "SL2 no list open: MENU, USB 1 and the knob are the player's, all of each press");

    oc = g_onkey_calls; mx_mark(); sl_hold(0x0208, 1000);
    MCHECK(g_onkey_calls == oc && mx_log("BRW_OPEN_KEY BROWSE") && mx_log("BRW_VIEW level=2 src=2 cat=5 n=0") && sl_shows(), "SL3 BROWSE held: our list, then SEARCH; the player hears nothing of it");
    mx_mark(); for (int i = 0; i < 6; i++) mx_press(0x4206, 0);
    MCHECK(mx_log("BRW_VIEW level=3 src=2 cat=5 n=[0-9]+ cur=0 '[A-Z]"), "SL4 PUSH, PUSH: letters, and at once the songs that have them");
    got[0] = 0xffffffffu; mx_mark(); mx_press(0x4310, 1);
    MCHECK(mx_quiet("BRW_LOAD") && got[0] == 0xffffffffu, "SL5 several songs are left: LOAD 1 goes to them and loads none");
    mk_turn(1); mx_press(0x4310, 1);
    MCHECK(mx_log("BRW_LOAD deck=1 USB1 track id 102 .Bravo.: asked the player") && got[0] == 0, "SL5 and there LOAD 1 loads the marked one");
    system("cp /dev/shm/extendrr/menu.raw ./songlist_search.raw");

    oc = g_onkey_calls; mx_mark(); sl_hold(0x4207, 800);
    MCHECK(mx_log("BRW_VIEW level=1 src=2 .*'TRACK'") && g_onkey_calls == oc, "SL6 BACK held: the top, what the one stick has");
    mx_mark(); mx_press(0x4206, 0); MCHECK(mx_log("BRW_VIEW level=3 src=2 cat=0 n=11 cur=0 'Alpha'"), "SL7 a tap of the knob is PUSH, on its release");
    mx_mark(); sl_hold(0x4206, 800); mk_turn(1); mk_turn(1); usleep(100000); MCHECK(mx_quiet("BRW_VIEW") && mx_quiet("BRW_LOAD") && g_onkey_calls == oc, "SL8 the knob held: the jump, no PUSH in it");
    mx_press(0x4206, 0); mx_mark(); mx_press(0x4310, 2); MCHECK(mx_log("BRW_LOAD deck=2 USB1 track id 103 .Charlie."), "SL9 two letters on is Charlie");
    mx_mark(); mx_press(0x020a, 0); mx_press(0x4206, 0); mk_turn(2 - 1); mk_turn(1); mx_press(0x4206, 0);
    MCHECK(mx_log("BRW_ORDER BPM") && g_onkey_calls == oc, "SL10 MENU, Sort by, BPM: the player does not see MENU");
    mx_mark(); mx_press(0x0204, 0); MCHECK(g_onkey_calls == oc && mx_log("BRW_VIEW level=0"), "SL11 USB 2 without a stick in it: the sticks, and the player's list stays shut");
    mx_mark(); mx_press(0x0203, 0); MCHECK(g_onkey_calls == oc && mx_log("BRW_VIEW level=1 src=2"), "SL12 USB 1: that stick");

    /* the player's own list. The words are looked at once; then functions of the bench stand in their place */
    W32(UI_BROWSE) = 2; mx_mark(); mx_press(0x020a, 0); mk_turn(1);      /* Stock list: the second row there */
    mx_press(0x4206, 0);
    if (refused) {
        MCHECK(mx_log("STOCKKEY_REFUSED the word at 0xee684 is not stock") && mx_quiet("BRW_CLOSED") && mx_quiet("BRW_STOCK"), "SL13 the player's key code is another one: said in the log, our list stays");
        mx_mark(); mx_press(0x4206, 0); MCHECK(mx_log("BRW_VIEW level=3 src=2 cat=0 n=11"), "SL14 and works on");
        return mx_result();
    }
    MCHECK(mx_log("BRW_STOCK the player.s own list was asked for \\(it is there\\)") && mx_log("BRW_CLOSED .the stock list") && !sl_pushes, "SL13 its list is under ours already: ours goes, no key is pressed");
    sl_jump(A_UIKEY_PUSH, (void *)sl_key_push); sl_jump(A_SET_FLG, (void *)sl_set_flag); W32(UI_BROWSE) = 1;
    mx_press(0x0208, 0); mx_mark(); mx_press(0x020a, 0); mk_turn(1);      /* Stock list: the second row there */
    mx_press(0x4206, 0);
    MCHECK(mx_log("BRW_CLOSED .the stock list") && sl_pushes == 2 && sl_push[0][0] == SK_BROWSE && sl_push[0][1] == 1 && sl_push[1][1] == 0 && !sl_push[0][2] && !sl_push[0][4] && sl_flags == 1, "SL14 from the decks: BROWSE is pressed and let go in the player's own way, once, then its task is woken");
    oc = g_onkey_calls; mk_key(0x4206, 0, 0, 0); mk_key(0x4206, 0, 2, 0); mk_key(0x020a, 0, 0, 0); mk_key(0x020a, 0, 2, 0); usleep(100000); MCHECK(g_onkey_calls == oc + 4, "SL15 there the keys are the player's again");
    mx_mark(); mx_press(0x0208, 0); MCHECK(mx_log("BRW_OPEN level 1"), "SL16 BROWSE: ours, where it was left");

    /* a stick with 7,400 songs, while it is open */
    mx_mark(); mx_pdb(7400); for (int i = 0; i < 6 && !mx_log("open rc=0, tracks 7400 \\(rc=0\\)"); i++) { }
    MCHECK(mx_log("open rc=0, tracks 7400 \\(rc=0\\)"), "SL17 7,400 songs"); usleep(1500000);
    mx_mark(); mx_press(0x4206, 0); MCHECK(mx_log("BRW_VIEW level=3 src=2 cat=0 n=7400"), "SL18 all of them in TRACK");
    sl_hold(0x4207, 800); mk_turn(4); mx_mark(); mx_press(0x4206, 0); mx_press(0x4206, 0); MCHECK(mx_log("BRW_VIEW level=3 src=2 cat=5 n=[0-9]+"), "SL19 and searched");
    mx_mark(); mx_deck(0, 101, 0, 0, 6, 1); mx_deck(1, 0, 0, 0, 10, 1); p32((uint8_t *)(uintptr_t)(0x1e291a4 + 0x1610 + 0x5c), 0, 7);      /* deck 2 loads, and the export changes */
    mx_pdb(7399); sleep(4); MCHECK(mx_quiet("tracks 7399"), "SL20 a changed library is not read while a deck loads");
    p32((uint8_t *)(uintptr_t)(0x1e291a4 + 0x1610 + 0x5c), 0, 18); for (int i = 0; i < 6 && !mx_log("open rc=0, tracks 7399 \\(rc=0\\)"); i++) { }
    MCHECK(mx_log("open rc=0, tracks 7399 \\(rc=0\\)"), "SL21 but after it");
    /* both songs under it: the whole screen; deck 1 has a song of the stick, deck 2 one that nobody knows */
    mx_press(0x0208, 0); SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nlist_foot = extendrr\nmenu_style = professional\nbrowse_settle_ms = 300\nbrowse_media = " MX_MEDIA "\nmenu_dump = /dev/shm/extendrr/menu.raw\n"); usleep(2500000);
    mx_mark(); mx_press(0x0208, 0); usleep(600000); struct stat st = { 0 }; stat("/dev/shm/extendrr/menu.raw", &st);
    MCHECK(mx_log("BRW_OPEN level") && st.st_size == 800 * 480 * 2, "SL22 list_foot = extendrr: the list has the whole screen");
    mx_mark(); mx_press(0x4207, 0); mk_turn(1); usleep(300000); MCHECK(mx_quiet("fell") && mx_quiet("BRW_CLOSED"), "SL23 and works on");
    system("grep -E 'BROWSE_TIME' /dev/shm/extendrr/extendrr.log | sed 's/^/    | /'");
    system("grep -E 'BRW_FIND|open rc=0, tracks 7400' /dev/shm/extendrr/extendrr.log | sed 's/^/    | /'");
    return mx_result();
}
