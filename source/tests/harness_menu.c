/* harness_menu.c -- ExtendRR bench: the INFO key and Save log, part of the modes `menu` and `browse`. Included by
 * harness.c after harness_live.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
/* what the player gets of INFO, in order: P press, L long press, R release, r release after a long press */
static char ik_got[16]; static int ik_n, ik_other;
static void ik_key(const uint8_t *k)
{
    if ((k[8] | k[9] << 8) != 0x0205) { ik_other++; return; }
    if (ik_n < 15) ik_got[ik_n++] = "PLRr??"[(k[11] & 15) > 5 ? 5 : k[11] & 15];
}
static int ik_is(const char *want) { int ok = !strcmp(ik_got, want); if (!ok) printf("     the player got '%s', not '%s'\n", ik_got, want); memset(ik_got, 0, sizeof ik_got); ik_n = 0; return ok; }
static void ik_start(void) { memset(ik_got, 0, sizeof ik_got); ik_n = ik_other = 0; g_onkey_extra = ik_key; }
#define IK_DOWN() mk_key(0x0205, 0, 0, 0)
#define IK_UP() mk_key(0x0205, 0, 2, 0)
#define IK_COUNT(pat) LIVECOUNT("MENU_KEY INFO " pat)
static int info_key_checks(void)
{
    int fails = 0, n, m;
    ik_start();
    IK_DOWN(); usleep(100000); m = ik_n; IK_UP(); usleep(50000);
    MCHECK(!m && ik_is("PR") && IK_COUNT("tap of 1[0-9][0-9] ms: handed to the player") == 1, "NI1 a tap of INFO: nothing until it is let go, then press and release, in that order, once");
    usleep(700000); mr_read(0); MCHECK(!mr.open && ik_is(""), "NI1b and nothing after it: no menu, no second press");
    n = LIVECOUNT("MENU_OPEN .INFO hold.");
    IK_DOWN(); usleep(400000); m = LIVECOUNT("MENU_OPEN .INFO hold."); mr_read(900);
    MCHECK(m == n && mr.open && LIVECOUNT("MENU_OPEN .INFO hold.") == n + 1 && IK_COUNT("held 5[0-9][0-9] ms: opens the menu") >= 1, "NI2 held: the menu after 500 ms, not before");
    mk_key(0x0205, 0, 1, 0); usleep(300000); mk_key(0x0205, 0, 3, 0); usleep(100000);
    mr_read(0); MCHECK(ik_is("") && mr.open && IK_COUNT("let go after") == 1, "NI2b the player never sees that press, its long press or its release; the menu stays");
    IK_DOWN(); usleep(150000); mr_read(0); m = mr.open; mk_key(0x0205, 0, 1, 0); usleep(500000); mk_key(0x0205, 0, 3, 0); usleep(100000); mr_read(0);
    MCHECK(m && mr.open && !strcmp(mr.page, "Guide") && ik_is("") && LIVECOUNT("MENU_OPEN .INFO hold.") == n + 1, "NI3 INFO with the menu open: the guide about this row and nothing else, also when it stays down");
    IK_DOWN(); usleep(60000); IK_UP(); usleep(150000); mr_read(0); MCHECK(mr.open && strcmp(mr.page, "Guide") && ik_is(""), "NI3a again: back on the row"); mk_shut();
    IK_DOWN(); usleep(60000); IK_UP(); MCHECK(ik_is("PR"), "NI3b and the next one is a tap again");
    /* never stuck, never lost */
    IK_DOWN(); usleep(80000); IK_DOWN(); m = ik_is("PR"); usleep(80000); IK_UP(); usleep(700000); mr_read(0);
    MCHECK(m && ik_is("PR") && !mr.open, "NI4 a press whose release never came, and another one: both reach the player");
    IK_DOWN(); usleep(50000); ik_other = 0; mk_key(0x4101, 1, 0, 0); mk_key(0x4101, 1, 2, 0); m = ik_other; usleep(50000); IK_UP();
    MCHECK(m == 2 && ik_is("PR"), "NI5 PLAY while INFO is held: at once, and INFO is still a tap");
    mk_key(0x4103, 1, 0, 0); IK_DOWN(); m = ik_n; usleep(700000); IK_UP(); mk_key(0x4103, 1, 2, 0); mr_read(0);
    MCHECK(m == 1 && ik_is("PR") && !mr.open && IK_COUNT("straight to the player .SHIFT.") == 1, "NI6 SHIFT + INFO: the player's at once, however long");
    mr_read(0); IK_DOWN(); usleep(80000); mk_open(); m = mr.open; IK_UP(); usleep(100000);
    MCHECK(m && ik_is("PR"), "NI7 SHIFT + MENU while INFO is held: the menu opens, INFO was a tap"); mk_shut();
    /* the main switch */
    IK_DOWN(); usleep(80000); SETKEY("mods", "off"); mr_read(0); m = mr.open; IK_UP(); usleep(100000);
    MCHECK(m ? ik_is("") : ik_is("PR"), "NI8 All mods switched off while INFO is held: the press is settled all the same"); mk_shut();
    IK_DOWN(); m = ik_n; usleep(60000); IK_UP(); MCHECK(m == 1 && ik_is("PR") && IK_COUNT("straight to the player .all mods off.") >= 1, "NI9 All mods off: the player's at once, no wait");
    IK_DOWN(); usleep(900000); mr_read(0); m = mr.open; IK_UP(); MCHECK(m && ik_is("PR") && !strcmp(mr.row, "All mods"), "NI9b held then: the player's, and the menu as well, on All mods"); mk_shut();
    SETKEY("mods", "on");
    IK_DOWN(); usleep(60000); m = ik_n; IK_UP(); MCHECK(!m && ik_is("PR"), "NI9c on again: a tap waits for its release again");
    g_onkey_extra = NULL;
    return fails;
}
/* the menu's thread is busy for longer than it may be: nothing waits for it */
static int info_key_stuck(void)
{
    int fails = 0, m;
    ik_start();
    IK_DOWN(); m = ik_n; IK_UP();
    MCHECK(m == 1 && ik_is("PR") && LIVECOUNT("MENU_KEY INFO straight to the player .the menu does not answer.") == 1, "NI10 the menu does not answer: INFO is the player's at once");
    g_onkey_extra = NULL;
    return fails;
}
/* no plane for the menu */
static int info_key_no_plane(void)
{
    int fails = 0, m;
    ik_start();
    IK_DOWN(); usleep(800000); m = ik_n; IK_UP();
    MCHECK(!m && ik_is("PR") && LIVECOUNT("MENU_KEY INFO stays the player.s: the menu could not open") == 1, "NI11 held, but the menu cannot open: the player gets that INFO after all");
    IK_DOWN(); m = ik_n; IK_UP(); MCHECK(m == 1 && ik_is("PR"), "NI11b and the next ones at once");
    g_onkey_extra = NULL;
    return fails;
}

/* where the menu opens again. Leaves it closed */
static int menu_place_checks(void)
{
    int fails = 0, left, up;
    mk_open(); mk_row("Display", "Deck colours"); mk_shut(); mk_open(); MCHECK(!strcmp(mr.page, "MODS") && strcmp(mr.row, "All mods"), "NP0 it opens on its first page, wherever it was left"); mk_shut();
    SETKEY("menu_opens", "last place");
    mk_open(); mk_row("Display", "Menu opens"); mk_key(0x4310, 1, 0, 0); mk_key(0x4310, 1, 2, 0); usleep(300000); mr_read(0); left = mr.open; mk_shut();
    MCHECK(left && mk_open() && !strcmp(mr.page, "This menu") && !strcmp(mr.row, "Menu opens") && !strcmp(mr.val, "LAST PLACE"), "NP1 LOAD leaves the menu open; closed, it opens again on the same page and row");
    mk_press(0x4207); up = !strcmp(mr.page, "Help") && !strcmp(mr.row, "This menu"); mk_press(0x4207); up &= !strcmp(mr.page, "MODS") && !strcmp(mr.row, "Help"); mk_press(0x4207); mr_read(300);
    MCHECK(up && !mr.open, "NP2 BACK goes up from there as usual, one page at a time, and from the first page out"); mk_shut();
    SETKEY("mods", "off"); mk_open(); left = !strcmp(mr.page, "MODS") && !strcmp(mr.row, "All mods"); mk_shut(); SETKEY("mods", "on");
    MCHECK(left, "NP3 All mods off meanwhile: that row is gone, it opens on All mods");
    mk_choose("Display", "Menu opens", 0); left = mk_open() && !strcmp(mr.page, "MODS") && strcmp(mr.row, "All mods"); mk_shut(); mk_choose("Display", "Menu opens", 0); mk_open();
    MCHECK(left && !strcmp(mr.row, "Menu opens"), "NP4 FIRST PAGE: on top, and LAST PLACE again"); mk_row("MODS", "All mods"); mk_shut(); SETKEY("menu_opens", "first page");
    return fails;
}

/* Logs and tests > Save log. root: the folder of the sticks, as /media on the player */
static int sl_press(void)
{
    mk_open();
    if (!mk_row("Logs and tests", "Save log")) { mk_shut(); return 0; }
    mk_push();
    for (int t = 0; t < 40; t++) { mr_read(100); if (strcmp(mr.val, "SAVE") && strcmp(mr.val, "SAVING")) break; }
    mk_shut();
    return 1;
}
static int savelog_checks(const char *root)
{
    int fails = 0;
    char c[700];
    #define SH(...) (snprintf(c, sizeof c, __VA_ARGS__), system(c) == 0)
    MCHECK(sl_press() && !strcmp(mr.val, "NO STICK") && SH("test -z \"$(find %s -name 'RRMOD[SX]*')\"", root), "SL1 no stick has ExtendRR.txt: it says NO STICK and writes nothing");
    SH("echo 'rrfx = on' > %s/usb1/sda/ExtendRR.txt", root);
    MCHECK(sl_press() && !strcmp(mr.val, "SAVED") && SH("test $(ls %s/usb1/sda/ExtendRR_LOG | wc -l) -eq 1 && ! ls %s/usb2/sdb1/ExtendRR_LOG 2>/dev/null", root, root), "SL2 SAVED: one new file, on the stick with ExtendRR.txt only");
    MCHECK(SH("f=%s/usb1/sda/ExtendRR_LOG/saved_log-1.txt; sed '/^0 tid=0 FINGERPRINT /d' \"$f\" > ./log_body; n=$(wc -c < ./log_body); test $n -gt 500 && head -c $n /dev/shm/extendrr/extendrr.log | cmp -s - ./log_body && grep -q 'SAVELOG to ' \"$f\"", root),
           "SL3 it is the log so far, byte for byte");
    SH("cp %s/usb1/sda/ExtendRR_LOG/saved_log-1.txt ./sl1; echo mine > ./sl_victim; ln -s $PWD/sl_victim %s/usb1/sda/ExtendRR_LOG/saved_log-2.txt", root, root);
    MCHECK(sl_press() && !strcmp(mr.val, "SAVED") && SH("cmp -s ./sl1 %s/usb1/sda/ExtendRR_LOG/saved_log-1.txt && test \"$(cat ./sl_victim)\" = mine && test -s %s/usb1/sda/ExtendRR_LOG/saved_log-3.txt", root, root),
           "SL4 again: a new name; the file from before and a link of that name are left alone");
    SH("mv %s/usb1/sda/ExtendRR_LOG ./sl_was; mkdir -p ./sl_elsewhere; ln -s $PWD/sl_elsewhere %s/usb1/sda/ExtendRR_LOG", root, root);
    MCHECK(sl_press() && !strcmp(mr.val, "FAILED") && SH("test -z \"$(ls ./sl_elsewhere)\"") && LIVELOG("SAVELOG failed: "), "SL5 ExtendRR_LOG is a link: FAILED, nothing is written behind it");
    SH("rm %s/usb1/sda/ExtendRR_LOG %s/usb1/sda/ExtendRR.txt; mkdir -p %s/usb3/sdc1", root, root, root);
    if (SH("mount -t tmpfs -o size=8k tmpfs %s/usb3/sdc1", root)) {
        SH("echo x > %s/usb3/sdc1/ExtendRR.txt", root);
        MCHECK(sl_press() && !strcmp(mr.val, "FAILED") && SH("test -z \"$(ls %s/usb3/sdc1/ExtendRR_LOG)\"", root), "SL6 the stick is full: FAILED, and no half file stays behind");
        MCHECK(SH("umount %s/usb3/sdc1", root), "SL7 the stick is let go: nothing of it is still open");
    } else printf("     SL6, SL7 not run: no right to mount here\n");
    { int n = LIVECOUNT("SAVELOG to "); usleep(700000); MCHECK(LIVECOUNT("SAVELOG to ") == n && n >= 3, "SL8 nothing is saved by itself"); }
    /* Log to USB: on, it writes itself, what is new goes behind it; off, nothing more */
    SH("echo x > %s/usb1/sda/ExtendRR.txt", root);
    int row = mk_choose("Logs and tests", "Log to USB", 0); usleep(2000000);
    #define ITSELF "f=%s/usb1/sda/ExtendRR_LOG/log-1.txt; sed '/^0 tid=0 FINGERPRINT /d' \"$f\" > ./log_body; n=$(wc -c < ./log_body); test $n -gt 500 && head -c $n /dev/shm/extendrr/extendrr.log | cmp -s - ./log_body"
    MCHECK(row && SH(ITSELF " && ls -i %s/usb1/sda/ExtendRR_LOG/log-1.txt > ./lu1", root, root, root), "SL9 Log to USB is ON: log-1.txt is there by itself, byte for byte the log");
    MCHECK(sl_press() && !strcmp(mr.val, "SAVED"), "SL10 Save log still works beside it"); usleep(6500000);
    MCHECK(SH(ITSELF " && grep -q 'SAVELOG wrote' %s/usb1/sda/ExtendRR_LOG/log-1.txt && ls -i %s/usb1/sda/ExtendRR_LOG/log-1.txt | cmp -s - ./lu1", root, root, root, root), "SL11 what is new is behind it 5 s later, in the same file");
    mk_choose("Logs and tests", "Log to USB", 0); usleep(1000000); SH("wc -c < %s/usb1/sda/ExtendRR_LOG/log-1.txt > ./lu2", root); sl_press(); usleep(5500000);
    MCHECK(!thread_named("xrr-logusb") && SH("wc -c < %s/usb1/sda/ExtendRR_LOG/log-1.txt | cmp -s - ./lu2", root), "SL12 OFF: its thread is gone, nothing more is written");
    #undef SH
    return fails;
}
