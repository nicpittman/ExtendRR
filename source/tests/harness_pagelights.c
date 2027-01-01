/* harness_pagelights.c -- ExtendRR bench: the lamps of the top row and of the sources, modes `pagelights` and
 * `pagelights_refused`. Neither says pagelights in its settings: it is on by itself. Included by harness.c after harness_taglist.c, whose player and stick it uses.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The ARM library itself: its hook in the player's ModeIndicator, two sticks, and the keys as the player brings them. The
 * first five instructions there are the player's; the rest of it is pl_mode_words(), with the rules read from its code.
 * All that can go wrong with the words: host_pagelights_test.c. The glow needs a real XDJ-RR.
 */
#include "../src/mods/pagelights/pagelights.h"
#define PL_WORD(i) W32(MODE_LED + 4u * (unsigned)(i))
static volatile int pl_calls, pl_blink;
static void pl_mode_words(void)                  /* what the player shows and which source it is on: UI_BROWSE */
{
    const int at = (int)W32(UI_BROWSE), from = (int)W32(UI_BROWSE + UIB_DEVICE);
    pl_calls++;
    for (int i = MODE_LED_REKORDBOX; i <= MODE_LED_MENU; i++) PL_WORD(i) = 0;
    if (at == 2) { PL_WORD(MODE_LED_BROWSE) = 1; PL_WORD(from == 2 ? MODE_LED_USB2 : MODE_LED_USB1) = 1; }
    if (at == 3) PL_WORD(MODE_LED_TAGLIST) = 1;
    if (at == 4) PL_WORD(MODE_LED_INFO) = 1;
    if (at == 6) PL_WORD(MODE_LED_MENU) = 1;
    if (pl_blink) PL_WORD(MODE_LED_USB2) = 4;
}
static void pl_round(void) { ((void (*)(void))(uintptr_t)A_MODE_IND)(); }
static const char *pl_lamps(void)                /* rekordbox MIDI USB1 USB2, BROWSE TAG LIST INFO MENU: '.' dark, '*' lit, '~' blinks */
{
    static char t[10]; int n = 0;
    pl_round();
    for (int i = MODE_LED_REKORDBOX; i <= MODE_LED_MENU; i++) { if (i == MODE_LED_BROWSE) t[n++] = ' '; t[n++] = PL_WORD(i) == 1 ? '*' : PL_WORD(i) ? '~' : '.'; }
    t[n] = 0; return t;
}
static void pl_is(const char *want, const char *what)       /* within a second: a page opens and closes on the menu's thread */
{
    const char *got = pl_lamps();
    for (int i = 0; i < 20 && strcmp(got, want); i++) { usleep(50000); got = pl_lamps(); }
    if (strcmp(got, want)) printf("     %s, wanted %s\n", got, want);
    MCHECK(!strcmp(got, want), what);
}
static int pl_mode(const char *how)
{
    const int refused = !strcmp(how, "_refused");
    fails = 0;
    tl_player(); up_page(A_MODE_IND); up_page(MODE_LED); W32(UI_BROWSE + UIB_DEVICE) = 3;
    static const uint32_t CODE[][2] = MODE_IND_CODE;
    W32(A_MODE_IND) = MODE_IND_W0; W32(A_MODE_IND + 4) = MODE_IND_W1; for (unsigned i = 0; i < sizeof CODE / sizeof *CODE; i++) W32(CODE[i][0]) = CODE[i][1];
    static const uint32_t REST[] = { 0xe59f0004u, 0xe12fff30u, 0xe8bd8070u };       /* ldr r0, [pc, #4]; blx r0; pop {r4-r6,pc}; the address */
    memcpy((void *)(uintptr_t)(A_MODE_IND + 16), REST, sizeof REST); W32(A_MODE_IND + 28) = (uint32_t)(uintptr_t)pl_mode_words;
    if (refused) W32(CODE[1][0]) ^= 1;
    __builtin___clear_cache((char *)(uintptr_t)A_MODE_IND, (char *)(uintptr_t)(A_MODE_IND + 32));
    system("cp -r " MX_MEDIA "/usb1 " MX_MEDIA "/usb2");
    SETCFG("rrfx = on\nbrowse = on\nbrowser = mods\nscreen_keys = extendrr\ntag_list = ours\nshift_help = off\nsplash = off\nmenu_style = professional\nbrowse_settle_ms = 300\nbrowse_media = " MX_MEDIA "\nmenu_dump = /dev/shm/extendrr/lights.raw\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    MCHECK(mx_log("open rc=0, tracks 11 \\(rc=0\\)"), "PL0 the sticks are read"); usleep(1500000);
    system("grep -o 'MODULE .*' /dev/shm/extendrr/extendrr.log | cut -d' ' -f2,3 | tr '\\n' ',' | sed 's/^/     modules: /'; echo");      /* the same in both modes, but for this one */
    if (refused) {
        MCHECK(shell_log("PAGE_LIGHTS REFUSED") && shell_log("MODULE pagelights REFUSED"), "PR1 one word of the player's code is not stock: the module refuses");
        MCHECK(W32(A_MODE_IND) == MODE_IND_W0 && !pl_calls, "PR2 and nothing of it was changed");
        MCHECK(shell_log("MODULE menu ON") && shell_log("MODULE browse ON") && shell_log("CORE_READY"), "PR2b the modules before and after it start as ever");
        pl_is(".... ....", "PR2c the decks: dark"); W32(UI_BROWSE) = 2; pl_is("..*. *...", "PR2d the player's list: its own lamps"); W32(UI_BROWSE) = 1;
        mx_press(0x0208, 0); pl_is(".... ....", "PR3 our list opens all the same, the lamps stay as the player has them");
        return mx_result();
    }
    MCHECK(W32(A_MODE_IND) != MODE_IND_W0 && !pl_calls, "PL1 hooked");
    pl_is(".... ....", "PL2 the decks: dark");
    W32(UI_BROWSE) = 2; pl_is("..*. *...", "PL3 the player's own list of USB 1: BROWSE and USB 1, as ever"); W32(UI_BROWSE) = 1;
    mx_press(0x0208, 0); pl_is(".... *...", "PL4 BROWSE, both sticks on the page: BROWSE");
    for (int i = 0; i < 12; i++) mk_turn(-1);
    char t[2][10]; int n = 0;
    /* the sticks' rows, wherever the first page has them: PUSH on each row, and BACK */
    for (int i = 0; i < 6 && n < 2; i++) {
        mx_press(0x4206, 0); usleep(200000); const char *got = pl_lamps();
        if (!strcmp(got, n ? "...* *..." : "..*. *...")) strcpy(t[n++], got);
        if (n < 2) { mx_press(0x4207, 0); usleep(200000); if (!strcmp(pl_lamps(), ".... ....")) mx_press(0x0208, 0); for (int k = 0; k < 12; k++) mk_turn(-1); for (int k = 0; k <= i; k++) mk_turn(1); usleep(200000); }
    }
    MCHECK(n >= 1, "PL5 the stick in USB 1 opened: BROWSE and USB 1"); MCHECK(n == 2, "PL6 the one in USB 2: BROWSE and USB 2");
    mx_press(0x4206, 0); mx_press(0x0205, 0); pl_is("...* *.*.", "PL7 INFO over its songs: INFO as well");
    pl_blink = 1; pl_is("...~ *.*.", "PL8 the stick is read: USB 2 blinks"); pl_blink = 0;
    mx_press(0x0209, 0); pl_is(".... .*..", "PL9 TAG LIST, empty: that lamp alone, no details are drawn"); mx_press(0x0209, 0); pl_is("...* *.*.", "PL9b and back");
    mx_press(0x420b, 0); usleep(300000); mx_press(0x0209, 0); pl_is(".... .**.", "PL9c TAG LIST with a song in it: its details over it");
    for (int i = 0; i < 3 && PL_WORD(MODE_LED_INFO); i++) { mx_press(0x0205, 0); usleep(200000); pl_lamps(); }
    pl_is(".... .*..", "PL10 without them: TAG LIST alone");
    mx_press(0x0208, 0); pl_is(".... ....", "PL11 closed: all dark");
    mx_press(0x020a, 0); pl_is(".... ...*", "PL12 MENU: MENU alone");
    W32(UI_BROWSE) = 2; pl_is(".... ...*", "PL13 also over the player's list");
    SETKEY("mods", "off"); pl_is("..*. *...", "PL14 All mods OFF: the player's own lamps"); W32(UI_BROWSE) = 1; pl_is(".... ....", "PL15 and dark on the decks");
    SETKEY("mods", "on"); MCHECK(!shell_log("CRASH"), "PL16 nothing crashed");
    system("grep -E 'PAGE_LIGHT' /dev/shm/extendrr/extendrr.log | sed 's/^/    | /'");
    return mx_result();
}
