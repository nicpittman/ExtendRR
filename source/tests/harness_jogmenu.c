/* harness_jogmenu.c -- ExtendRR bench: harness mode `jogadjust_menu`: MODS menu > Decks > Jog adjust, its row and the
 * page behind CUSTOM (src/mods/jog/jog_page.c), with the real menu. Included by harness.c after harness_rows.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define JM_X(n) JLLOG("JOG_PAGE left at " n "$")
static void jm_push(void) { mk_key(0x4206, 0, 0, 0); mk_key(0x4206, 0, 2, 0); usleep(150000); }
static void jm_back(void) { mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); usleep(150000); mr_read(500); }
static void jm_turn(int d, int n) { for (int i = 0; i < n; i++) { mk_key(0x4206, 1, 4, d); usleep(30000); } usleep(150000); }
static void jm_shot(const char *to) { char c[160]; usleep(200000); snprintf(c, sizeof c, "[ -z \"$JOG_OUT\" ] || cp /dev/shm/extendrr/menu.raw \"$JOG_OUT/%s.raw\"", to); if (system(c)) printf("     no picture %s\n", to); }
static uint32_t jm_sum(void)                     /* of the menu's picture now */
{
    uint32_t h = 2166136261u; int c; usleep(250000); FILE *f = fopen("/dev/shm/extendrr/menu.raw", "rb"); if (!f) return 0;
    while ((c = fgetc(f)) != EOF) h = (h ^ (uint32_t)c) * 16777619u;
    fclose(f); return h;
}
static int jm_pick(const char *val)              /* the row's chooser to val, and PUSH */
{
    mk_press(0x4206); if (!mr.edit) return 0;
    for (int way = -1; way <= 1; way += 2) for (int i = 0; i < 3 && strcmp(mr.val, val); i++) { mr_read(0); mk_key(0x4206, 1, 4, way); mr_read(200); }
    int ok = !strcmp(mr.val, val); if (!strcmp(val, "CUSTOM")) jm_shot("choose"); mk_press(0x4206); mr_read(300); return ok;
}
static int jogadjust_menu_mode(void)
{
    static const struct { uint32_t a; int (*f)(void *, int); } G[5] = { { 0x439e0, jl_isplaying }, { 0x45100, jl_isspinning }, { 0x451b0, jl_isspinning2 }, { 0x447e8, jw_isscanning }, { 0x44c20, jw_isvinyl } };
    map_page(0x43000); map_page(0x44000); map_page(0x45000); map_page(0x277000);
    for (int i = 0; i < 5; i++) { stub(G[i].a, (void *)G[i].f); W32(G[i].a + 8) = 0xe59f4090u; W32(G[i].a + 12) = 0xe5940000u; }
    W32(0x277ee4) = 0xe5952014u; W32(0x277f00) = 0xe5953010u; g_onkey_extra = jw_player;
    SETCFG("rrfx = on\nmenu_rows = on\nmenu_style = professional\nmenu_dump = /dev/shm/extendrr/menu.raw\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    usleep(1000000);
    int ok = mk_open() && mk_row("Decks", "Jog adjust");
    MCHECK(ok && !strcmp(mr.val, "MEDIUM"), "JM1 the row is on Decks and says MEDIUM"); jm_shot("row");
    ok = jm_pick("LOW"); jw_throw(0, 4, 0.9f);
    MCHECK(ok && !strcmp(mr.val, "LOW") && !strcmp(mr.page, "Decks") && jw_is(-5), "JM2 LOW: counts at once, the row says so, no page opens");
    ok = jm_pick("CUSTOM"); jm_shot("low"); jw_throw(0, 4, 0.9f);
    MCHECK(ok && !strcmp(mr.page, "Jog adjust") && jw_is(-5), "JM3 CUSTOM opens the page, at the value of LOW");
    jm_turn(1, 8); jm_shot("custom"); jw_throw(0, 4, 0.9f); MCHECK(jw_is(3), "JM4 eight steps up with the page open: +3, and a throw is worked out with it");
    jm_push(); jm_shot("medium"); jw_throw(0, 4, 0.9f); MCHECK(jw_bits(), "JM5 PUSH: MEDIUM to compare, bit for bit the wheel's");
    jm_push(); jw_throw(1, -4, 0.9f); MCHECK(jw_is(3), "JM6 PUSH again: +3 is back, on the other deck too");
    /* VINYL, live and per deck, without a key */
    uint32_t on = jm_sum(), off1, off2, none; jw_vin[0] = 0; off1 = jm_sum(); jm_shot("vinyl1"); jw_vin[0] = 1; jw_vin[1] = 0; off2 = jm_sum(); jm_shot("vinyl2"); jw_vin[0] = 0; none = jm_sum(); jm_shot("vinyl0"); jw_vin[0] = jw_vin[1] = 1;
    MCHECK(on && off1 != on && off2 != on && off2 != off1 && none != on && none != off1 && none != off2 && jm_sum() == on, "JM15 VINYL off on deck 1, on deck 2, on both: the page shows each at once, and on again as before");
    jm_turn(10, 9); jm_shot("most"); jw_throw(0, 4, 0.9f); MCHECK(jw_is(8), "JM7 quick turns, nine: it stops at +8, one step a detent");
    jm_turn(-1, 20); jw_throw(0, 4, 0.9f); MCHECK(jw_is(-8), "JM8 and at -8"); jm_turn(1, 11);
    jm_back(); MCHECK(JM_X("3") && !strcmp(mr.page, "Decks") && !strcmp(mr.row, "Jog adjust") && !strcmp(mr.val, "CUSTOM +3"), "JM9 BACK: on the row again, which says CUSTOM +3");
    mk_shut(); jw_throw(0, 4, 0.9f); MCHECK(!mr.open && jw_is(3), "JM10 the menu closed: it stays");
    /* left with the page open: the menu still opens on its first page */
    mk_open(); ok = mk_row("Decks", "Jog adjust") && jm_pick("CUSTOM") && !strcmp(mr.page, "Jog adjust"); mk_shut(); mk_open(); usleep(200000);
    MCHECK(ok && mr.open && !strcmp(mr.page, "MODS"), "JM11 closed on the page, opened again: on the first page");
    SETKEY("mods", "off"); int t = 0, u = 0;      /* the settings poll takes its time on a busy machine: waited for, with an end */
    for (ok = 0; t < 20 && !ok; t++) { usleep(250000); jw_throw(0, 4, 0.9f); ok = jw_bits(); }
    MCHECK(ok, "JM12 All mods off: the player's own feel");
    mk_shut(); mk_open(); for (; u < 20 && strcmp(mr.page, "MODS"); u++) mr_read(250);
    MCHECK(mr.open && !strcmp(mr.page, "MODS"), "JM16 and the menu opens on its first page"); printf("off after %d throws, page %s after %d more reads\n", t, mr.page, u); mk_shut();
    SETKEY("mods", "on"); usleep(700000); jw_throw(0, 4, 0.9f); MCHECK(jw_is(3), "JM13 on again: +3 as before");
    mk_open(); ok = mk_row("Decks", "Jog adjust") && jm_pick("MEDIUM"); jw_throw(0, 4, 0.9f); MCHECK(ok && jw_bits() && !strcmp(mr.val, "MEDIUM"), "JM14 MEDIUM from the row"); mk_shut();
    MCHECK(JLLOG("CORE_READY"), "M4 core ready");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
