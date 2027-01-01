/* harness_acue.c -- ExtendRR bench: harness modes `acue` and `acue_refused` (src/mods/autoplay/acue.c).
 * Included by harness.c after harness_autoplay.c, whose stand-in of the player's setting it uses.
 *
 * Stand-ins: the player's settings table with AUTO CUE of both decks in it, a setter that switches both off when
 * AUTO PLAY MODE goes on, as the player does, and the AUTO CUE switch behind its real first two words.
 * Everything is done with the row Decks > Autoplay of the MODS menu, by its keys.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static uint32_t ac_table[4 * 35];                /* entries 12, 105, AUTO CUE deck 1, deck 2 */
static volatile int ac_n, ac_bad, ac_sets, ac_rows;      /* calls of the AUTO CUE switch; with anything but deck 0 / 1 and on = 1; of the Autoplay setter */
#define AC_AP   ac_table[35 + 34]
#define AC_D(d) ac_table[70 + 35 * (d) + 34]
static void ac_acue(uint32_t deck, uint32_t on) { ac_n++; if (deck > 1 || (on != 1 && !(ac_rows && !on))) ac_bad++; else AC_D(deck) = on; }      /* off: only from the two rows of the menu */
static void ac_set(uint32_t watcher, uint32_t on) { (void)watcher; ac_sets++; if (AC_AP == (on == 1 ? 145u : 144u)) return; AC_AP = on == 1 ? 145 : 144; if (on == 1) AC_D(0) = AC_D(1) = 0; }
static const uint32_t AC_PAGE[] = { 0xbc000, 0x244000, 0x276000, 0x29b000, 0x29c000, 0x471000, 0x474000 };
#define AC_PAGES ((int)(sizeof AC_PAGE / sizeof *AC_PAGE))
static void ac_standins(void)
{
    static const uint32_t W[][2] = { AC_CODE };
    ap_standins();
    for (int i = 0; i < AC_PAGES; i++) map_page(AC_PAGE[i]);
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) W32(W[i][0]) = W[i][1];
    stub(0xbcd94, ac_acue); stub(0xbcdc4, ac_acue);                /* deck 0 falls through to the first, deck 1 is sent to the second */
    W32(0x239d68) = (uint32_t)(uintptr_t)ac_set;
    ac_table[0] = 12; ac_table[35] = 105; AC_AP = 144; ac_table[70] = 0x10000001; ac_table[105] = 0x10000002;
    ap_settings[0x164 / 4] = (uint32_t)(uintptr_t)ac_table; ap_settings[0x16c / 4] = 4;
    __builtin___clear_cache((char *)0xbc000, (char *)0xbd000); __builtin___clear_cache((char *)0x239000, (char *)0x23a000);
}
static int ac_push(uint32_t want)                /* the row, one push: 1 = the setter was called once and the setting is that now */
{
    int n = ac_sets;
    mk_press(0x4206); usleep(150000);
    return ac_sets == n + 1 && AC_AP == want;
}
static void ac_put(uint32_t d1, uint32_t d2) { AC_D(0) = d1; AC_D(1) = d2; ac_n = 0; }

static int acue_mode(const char *mode)
{
    static uint32_t before[AC_PAGES][1024];
    int refused = !strcmp(mode, "acue_refused"), same = 1;
    ac_standins();
    { void (*sw)(int, int) = (void (*)(int, int))(uintptr_t)0xbcd8c; sw(1, 1); int two = AC_D(0) == 0 && AC_D(1) == 1; sw(0, 1);
      MCHECK(two && AC_D(0) == 1 && ac_n == 2 && !ac_bad, "C- bench: the AUTO CUE switch works from the player's first words on, each deck by itself"); }
    if (refused) W32(0x276048) = 0xebf7473eu;                      /* the engine's call in onEv_ACueOnOff goes elsewhere */
    for (int i = 0; i < AC_PAGES; i++) memcpy(before[i], (void *)(uintptr_t)AC_PAGE[i], 4096);
    SETCFG("rrfx = on\nautoplay = on\nbrowse = off\nsplash = off\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(900000);
    MCHECK(mk_open() && mk_row("Decks", "Autoplay"), "C0 the menu is on Decks > Autoplay");
    ac_put(1, 1);
    if (refused) {
        int on = ac_push(145), gone = !AC_D(0) && !AC_D(1), off = ac_push(144);
        MCHECK(on && gone && off, "C1 one word of the AUTO CUE switch is not stock: Autoplay goes on and off as before");
        MCHECK(!ac_n && !AC_D(0) && !AC_D(1) && ALOG("AUTOPLAY_REFUSED AUTO CUE: the word at 0x276048 is ebf7473e, not ebf7473d"), "C2 and AUTO CUE is not touched: refused, the log names the word");
        MCHECK(ALOG("AUTOPLAY_READY") && ALOG("MODULE rrfx ON") && ALOG("CORE_READY") && !ALOG("AUTOPLAY_ACUE"), "C3 everything else runs");
    } else {
        for (int i = 0; i < 12; i++) { mk_key(0x4206, 1, 4, i & 1 ? -1 : 1); usleep(30000); }
        usleep(150000); mk_row("Decks", "Autoplay");
        MCHECK(!ac_n && !ac_sets, "C1 turning the knob over the row calls nothing");
        int on = ac_push(145);
        MCHECK(on && !AC_D(0) && !AC_D(1) && !ac_n, "C2 ON: the player takes AUTO CUE from both decks, we call nothing");
        int off = ac_push(144);
        MCHECK(off && AC_D(0) == 1 && AC_D(1) == 1 && ac_n == 2 && ALOG("AUTOPLAY_ACUE deck 1 and 2: on again"), "C3 OFF: both decks have it again, one call each");
        for (int i = 0; i < 2; i++) { ac_put(!i, i); on = ac_push(145); off = ac_push(144); same &= on && off && AC_D(0) == (uint32_t)!i && AC_D(1) == (uint32_t)i && ac_n == 1; }
        MCHECK(same, "C4 only one deck had it: only that one gets it back, either way round");
        ac_put(0, 0); on = ac_push(145); off = ac_push(144);
        MCHECK(on && off && !ac_n && !AC_D(0) && !AC_D(1), "C5 no deck had it: none gets it");
        ac_put(1, 1); on = ac_push(145); AC_D(0) = 1; off = ac_push(144);
        MCHECK(on && off && !ac_n && AC_D(0) == 1 && !AC_D(1) && ALOG("AUTOPLAY_ACUE deck 1 and 2: changed since, stays as it is"), "C6 AUTO CUE of deck 1 switched on by hand in between: it stays as the person left it");
        ac_put(0, 0); AC_AP = 145; mk_shut(); mk_open(); mk_row("Decks", "Autoplay"); off = ac_push(144);
        MCHECK(off && !ac_n, "C7 Autoplay went on outside the menu: OFF gives nothing back, not even the note of C6");
        MCHECK(!ac_bad, "C8 the switch only ever got deck 0 or 1, on");
        mk_shut(); ac_rows = 1; ac_put(1, 1); SETKEY("menu_style", "professional"); mk_open(); int row = mk_row("Player settings", "Auto cue deck 1"); usleep(300000); mk_press(0x4206); usleep(150000); int one = row && !AC_D(0) && AC_D(1) == 1 && ac_n == 1;
        mk_press(0x4206); usleep(150000); one &= AC_D(0) == 1 && ac_n == 2; row = mk_row("Player settings", "Auto cue deck 2"); mk_press(0x4206); usleep(150000);
        MCHECK(one && row && AC_D(0) == 1 && !AC_D(1) && !ac_bad && ALOG("ACUE deck 1 -> OFF: the player has it") && ALOG("ACUE deck 2 -> OFF: the player has it"), "C10 the rows Auto cue deck 1 and 2: one push, one call of the player's own switch, that deck only");
    }
    mk_shut();
    same = 1; for (int i = 0; i < AC_PAGES; i++) same &= !memcmp(before[i], (void *)(uintptr_t)AC_PAGE[i], 4096);
    MCHECK(same, "C9 no word of the player is changed for this");
    system("grep AUTOPLAY /dev/shm/extendrr/extendrr.log | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
