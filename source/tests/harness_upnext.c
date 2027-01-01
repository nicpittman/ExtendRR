/* harness_upnext.c -- ExtendRR bench: UP NEXT's keys, as the player sends them (mode `browse`). Included by
 * harness.c before main().
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * TAG TRACK in our list and in the player's own, SHIFT + TAG LIST, and BROWSE with our list open. The player's two
 * copies of its list are made up at their addresses (abi/rr108.h: UIB_*, DBS_*). upnext_checks() leaves the player on
 * its play screen and nothing of ours open.
 */
#include "../src/abi/rr108.h"
#define ULOG(pat) (system("grep -q -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
#define UCOUNT(pat, n) (system("test $(grep -c -- '" pat "' /dev/shm/extendrr/extendrr.log) -eq " #n) == 0)
static void up_page(uintptr_t a) { unsigned char in; if (mincore((void *)(a & ~0xfffu), 4096, &in)) map_page(a); }     /* a page in use stays as it is (msync says yes to all under qemu) */
static void up_key(unsigned id, int shift)
{
    if (shift) mk_key(0x4103, 1, 0, 0);
    mk_key(id, 0, 0, 0); usleep(30000); mk_key(id, 0, 2, 0);
    if (shift) mk_key(0x4103, 1, 2, 0);
    usleep(400000);
}
static int up_size(int h) { struct stat st; return stat("/dev/shm/extendrr/menu.raw", &st) == 0 && st.st_size % (8 * h * 2) == 0 && st.st_size < 310 * h * 2 && time(NULL) - st.st_mtime < 5; }

static uint8_t up_state[DBS_ROWS(DBS_LEVELS)] __attribute__((aligned(4)));
static void up_row(unsigned row, const char *title, uint32_t id)     /* on the screen, and as the browse server has it */
{
    uint8_t *d = up_state + DBS_ROWS(1) + 4 + row * DBS_ROW_STRIDE;
    brw_line(row, title, id != 0);
    memset(d, 0, DBS_ROW_STRIDE); memcpy(d, &id, 4);
    for (unsigned i = 0; title[i]; i++) d[DBS_ROW_TEXT + 2 * i] = (uint8_t)title[i];
}
static void upnext_checks(void)
{
    static const uint32_t C[][3] = { DBS_CODE };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) { up_page(C[i][0]); W32(C[i][0]) = C[i][1]; W32(C[i][0] + 4) = C[i][2]; }
    up_page(DBS_STATE); up_page(UIB_LINES + UIB_LIST_STRIDE);
    W32(DBS_STATE) = (uint32_t)(uintptr_t)up_state; W32(UI_BROWSE) = 1;
    int oc = g_onkey_calls;
    up_key(0x0209, 1);
    MCHECK(g_onkey_calls == oc + 2 && ULOG("BRW_OPEN_KEY SHIFT + TAG LIST") && ULOG("BRW_VIEW level=3 .*cat=16 n=0"), "BU1 SHIFT + TAG LIST on the play screen: UP NEXT opens, empty; TAG LIST kept from the player");
    up_key(0x0209, 1); MCHECK(ULOG("BRW_CLOSED (UP NEXT)") && g_onkey_calls == oc + 4, "BU2 once more: closed");
    up_key(0x0209, 0); MCHECK(g_onkey_calls == oc + 6 && UCOUNT("BRW_OPEN_KEY SHIFT + TAG LIST", 1), "BU3 plain TAG LIST is the player's");

    /* the player's own list: Alpha Night, Beta, and a folder */
    memset(up_state, 0, sizeof up_state); W32((uintptr_t)up_state) = 2; W32((uintptr_t)up_state + DBS_LEVEL) = 1;
    for (unsigned r = 0; r < UIB_ROWS; r++) brw_line(r, "", 0);
    up_row(0, "Alpha Night", 101); up_row(1, "Beta", 303); up_row(2, "Folder", 0); W32((uintptr_t)up_state + DBS_ROWS(1)) = 3;
    W32(UI_BROWSE + UIB_ACTIVE_LIST) = 0; W32(UI_BROWSE + UIB_CURSOR) = 0; W32(UI_BROWSE + UIB_MENU) = 0; W32(UI_BROWSE + UIB_DEVICE) = 3; W32(UI_BROWSE) = 2; usleep(300000);
    oc = g_onkey_calls; up_key(0x420b, 0); MCHECK(g_onkey_calls == oc + 2 && !ULOG("UPNEXT"), "BU4 the player's own list: plain TAG TRACK is the player's");
    oc = g_onkey_calls; up_key(0x420b, 1);
    MCHECK(g_onkey_calls == oc + 2 && ULOG("UPNEXT the player.s list: USB1 number 101 after") && ULOG("UPNEXT added: 1 in the queue"), "BU5 SHIFT + TAG TRACK there: the song under its cursor is queued, TAG TRACK kept from the player");
    MCHECK(up_size(32), "BU6 and a small box says so");
    W32(UI_BROWSE + UIB_CURSOR) = 2; oc = g_onkey_calls; up_key(0x420b, 1); MCHECK(g_onkey_calls == oc + 4 && UCOUNT("UPNEXT ", 2), "BU7 on a folder: the player's, nothing queued");
    W32(UI_BROWSE + UIB_CURSOR) = 1; W32((uintptr_t)up_state + DBS_ROWS(1) + 4) = 999; up_row(0, "Another", 7); brw_line(0, "Alpha Night", 1);
    oc = g_onkey_calls; up_key(0x420b, 1); usleep(400000); MCHECK(g_onkey_calls == oc + 2 && ULOG("not certain which song, nothing done") && UCOUNT("UPNEXT added", 1), "BU8 the player's two copies differ: nothing is queued, whatever it is");
    up_row(0, "Alpha Night", 101); up_key(0x420b, 1); MCHECK(ULOG("UPNEXT added: 2 in the queue"), "BU9 they agree again: Beta is second");
    W32(UI_BROWSE) = 1; usleep(200000);

    /* our own list */
    up_key(0x0209, 1); MCHECK(ULOG("BRW_VIEW level=3 .*cat=16 n=2 cur=0 .Alpha Night"), "BU10 UP NEXT shows both, in order");
    oc = g_onkey_calls; up_key(0x420b, 0); MCHECK(g_onkey_calls == oc && ULOG("UPNEXT taken out: 1 in the queue") && ULOG("BRW_VIEW level=3 .*cat=16 n=1 cur=0 .Beta"), "BU11 our list open: plain TAG TRACK is ours (the player would tag the song of the list behind) and takes the song out");
    up_key(0x420b, 1); MCHECK(g_onkey_calls == oc + 2 && ULOG("UPNEXT taken out: 0 in the queue"), "BU12 SHIFT + TAG TRACK does the same: the last one");
    oc = g_onkey_calls; int closed = system("exit $(grep -c 'BRW_CLOSED (top-row' /dev/shm/extendrr/extendrr.log)") >> 8;
    mk_key(0x0208, 0, 0, 0); usleep(150000); int early = system("exit $(grep -c 'BRW_CLOSED (top-row' /dev/shm/extendrr/extendrr.log)") >> 8;
    mk_key(0x0208, 0, 2, 0); usleep(150000); int now = system("exit $(grep -c 'BRW_CLOSED (top-row' /dev/shm/extendrr/extendrr.log)") >> 8;
    MCHECK(early == closed && now == closed + 1 && g_onkey_calls == oc, "BU14 BROWSE with our list open: a tap closes it when it is let go (held it searches); press and release are kept from the player");
    mk_key(0x0208, 0, 0, 0); mk_key(0x0208, 0, 2, 0); usleep(150000); MCHECK(g_onkey_calls == oc + 2, "BU15 the next one is the player's (Song list = PIONEER)");
}
/* BROWSE is held while the stick goes: around the bench's own removal of USB1 */
static int up_oc;
static void upnext_browse_held(void) { up_key(0x0209, 1); up_oc = g_onkey_calls; mk_key(0x0208, 0, 0, 0); usleep(150000); }
static void upnext_browse_let_go(void)
{
    int kept = g_onkey_calls == up_oc;
    mk_key(0x0208, 0, 2, 0); usleep(150000);
    MCHECK(kept && g_onkey_calls == up_oc, "BU16 BROWSE held in our list while the stick is pulled: all of it stays kept");
    mk_key(0x0208, 0, 0, 0); mk_key(0x0208, 0, 2, 0); usleep(150000);        /* held it searched: a tap closes the list */
    mk_key(0x0208, 0, 0, 0); mk_key(0x0208, 0, 2, 0); usleep(150000); MCHECK(g_onkey_calls == up_oc + 2, "BU17 then BROWSE is the player's again");
}
