/* harness_autoplay.c -- ExtendRR bench: harness modes `autoplay` and `autoplay_refused`
 * (src/mods/autoplay). Included by harness.c just before main().
 *
 * Stand-ins: ui::DbProxy::reqLoadNext with its real words around the one call, a fake
 * db::DbIF::request_NextTrackChange behind its real first four words, the player's settings table.
 * Checks here: exactly one word of the player changes, a song that is not from our list goes to the
 * player's own function with its arguments and comes back with its answer, a changed word refuses.
 * The list itself is checked in tests/host_autoplay_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static volatile uint32_t ap_db, ap_deck, ap_n; static volatile int ap_rc;
static int ap_next(uint32_t db, uint32_t deck) { ap_db = db; ap_deck = deck; ap_n++; return ap_rc; }

#define ALOG(pat) (system("grep -q -E -- '" pat "' /dev/shm/extendrr/extendrr.log") == 0)
static const uint32_t AP_PAGE[] = { 0x2b3000, 0x101000, 0xdf000, 0x239000, 0x299000 };
static uint32_t ap_settings[128], ap_table[3 * 35];
/* the setter: its first two words, then ap_set gets the 0 / 1 (r1), as the player's stores 144 / 145 */
static void ap_set(uint32_t watcher, uint32_t on) { (void)watcher; ap_table[35 + 34] = on == 1 ? 145 : 144; }
static void ap_standins(void)
{
    static uint32_t uiobj[32];
    for (int i = 0; i < 5; i++) map_page(AP_PAGE[i]);
    /* bool reqLoadNext(channel 1 / 2): its own words from 0x2b3b98 on, a plain start before them */
    static const uint32_t A[] = { 0xe92d40f8, 0xe1a04000, 0xe59f0000, 0xea000006, 0x0000dbdb };           /* push; mov r4, r0; ldr r0, =db; b 0x2b3b98 */
    memcpy((void *)0x2b3b6c, A, sizeof A);
    static const uint32_t B[] = { 0xe2541001, 0x13a01001, 0, 0xe2700001, 0x33a00000, 0xe8bd80f8 };
    memcpy((void *)0x2b3b98, B, sizeof B); W32(0x2b3ba0) = pf_bl(0x2b3ba0, 0x1012a0);
    static const uint32_t C[] = { 0xe92d4070, 0xe2914000, 0xe24dd048, 0xe1a05000, 0xe59fc008, 0xe12fff3c, 0xe28dd048, 0xe8bd8070 };
    memcpy((void *)0x1012a0, C, sizeof C); W32(0x1012c0) = (uint32_t)(uintptr_t)ap_next;              /* ldr ip, =ap_next; blx ip; add; pop */
    /* the setting's words and one table: ON */
    static const uint32_t S[][2] = { { 0xdff34, 0xe59f301c }, { 0xdff38, 0xe1a01000 }, { 0xdff3c, 0xe5933000 }, { 0xdff40, 0xe3530000 }, { 0xdff44, 0x012fff1e }, { 0xdff48, 0xe5930038 }, { 0xdff4c, 0xe3500000 }, { 0xdff50, 0x012fff1e },
        { 0xdff54, 0xea05677d }, { 0xdff58, 0x187266c }, { 0x239d50, 0xe92d47f0 }, { 0x239d54, 0xe3510001 }, { 0x239d58, 0xe59fc008 }, { 0x239d5c, 0xe12fff3c }, { 0x239d60, 0x03a05091 }, { 0x239d64, 0xe8bd87f0 },
        { 0x239f5c, 0xe58a5088 }, { 0x299148, 0xe3110201 }, { 0x29914c, 0xe92d4030 }, { 0x239c78, 0xe597c16c }, { 0x239c80, 0xe3a0408c }, { 0x239c9c, 0xe3530069 }, { 0x239d34, 0xe5960088 }, { 0x239d3c, 0xe2401091 }, { 0x239d4c, 0x1872f60 } };
    for (unsigned i = 0; i < sizeof S / sizeof *S; i++) W32(S[i][0]) = S[i][1];
    W32(0x239d68) = (uint32_t)(uintptr_t)ap_set;
    ap_table[0] = 12; ap_table[35] = 105; ap_table[35 + 34] = 145; ap_table[70] = 160;
    ap_settings[0] = 0x474918; ap_settings[0x164 / 4] = (uint32_t)(uintptr_t)ap_table; ap_settings[0x16c / 4] = 3;
    W32(0x1872f60) = (uint32_t)(uintptr_t)ap_settings;
    if (!W32(0x187266c)) { uiobj[0x38 / 4] = 0x5a5a; W32(0x187266c) = (uint32_t)(uintptr_t)uiobj; }
    for (int i = 0; i < 5; i++) __builtin___clear_cache((char *)(uintptr_t)AP_PAGE[i], (char *)(uintptr_t)AP_PAGE[i] + 4096);
}
typedef int (*ap_req)(int channel);
#define AP_ASK ((ap_req)(uintptr_t)0x2b3b6c)

static int autoplay_mode(const char *mode)
{
    enum { N = 1024 };
    static uint32_t before[5][N];
    int refused = !strcmp(mode, "autoplay_refused");
    ap_standins();
    { void (*set)(int) = (void (*)(int))(uintptr_t)0xdff34; set(0); int off = ap_table[35 + 34] == 144; set(1);
      MCHECK(off && ap_table[35 + 34] == 145, "A- bench: the player's setter works from its own first words on"); }
    if (refused) W32(0x2b3ba4) = 0xe2700002;
    __builtin___clear_cache((char *)0x2b3b98, (char *)0x2b3bb0);
    ap_req ask = AP_ASK;
    if (!refused) {
        ap_rc = 0; int r0 = ask(1); uint32_t d0 = ap_deck, db = ap_db; ap_rc = -1; int r1 = ask(2);
        MCHECK(r0 == 1 && r1 == 0 && d0 == 0 && ap_deck == 1 && db == 0xdbdb, "A0 bench: the stand-in answers yes for 0, no for -1 (before loading)");
    }
    for (int i = 0; i < 5; i++) memcpy(before[i], (void *)(uintptr_t)AP_PAGE[i], 4096);
    SETCFG("rrfx = on\nautoplay = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(700000);
    int changed = 0, at = 0;
    for (int i = 0; i < 5; i++) for (int k = 0; k < N; k++) if (((volatile uint32_t *)(uintptr_t)AP_PAGE[i])[k] != before[i][k]) { changed++; at = (int)AP_PAGE[i] + 4 * k; }
    if (refused) {
        MCHECK(!changed && ALOG("AUTOPLAY_REFUSED the next song: the word at 0x2b3ba4 is e2700002, not e2700001") && !ALOG("AUTOPLAY_READY"), "A1 one word after the call is not stock: refused, nothing changed");
        MCHECK(ALOG("MODULE autoplay REFUSED") && ALOG("MODULE rrfx ON") && ALOG("CORE_READY") && !ALOG("HOOKED call site 0x2b3ba0"), "A2 the other modules load as usual");
    } else {
        MCHECK(changed == 1 && at == 0x2b3ba0 && ALOG("HOOKED call site 0x2b3ba0"), "A1 ready: exactly one word of the player is changed, the call at 0x2b3ba0");
        MCHECK(ALOG("AUTOPLAY_READY our list goes on when the player.s AUTO PLAY MODE is on .now ON."), "A2 the player's setting is read from its own table (ON)");
        ap_n = 0; int ok = 1;
        for (int i = 0; i < 2000; i++) {
            int ch = 1 + (i & 1); ap_rc = i % 3 ? -1 : 0; ap_db = ap_deck = 99;
            int r = ask(ch);
            ok &= r == (ap_rc == 0) && ap_deck == (uint32_t)(ch - 1) && ap_db == 0xdbdb && ap_n == (uint32_t)i + 1;
        }
        MCHECK(ok, "A3 2000 questions about songs that are not from our list: the player's own function gets object and deck unchanged, its answer goes back");
        ap_settings[0] = 0; ap_rc = 0;
        MCHECK(ask(1) == 1, "A4 the settings object goes away: still the player's own answer");
    }
    system("grep AUTOPLAY /dev/shm/extendrr/extendrr.log | cut -c1-200");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
