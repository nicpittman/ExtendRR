/* harness_views.c -- ExtendRR bench: harness modes `views` and `views_refused`: what CDJ View reads beside the numbers
 * (src/mods/cdjview/cdjfeed_more.c), seen on the picture. Included by harness.c after harness_cdjview.c and harness_acue.c, whose
 * decks, screens and settings it uses.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static uint32_t vw_table[5 * 35];                              /* AUTO PLAY MODE, AUTO CUE deck 1 and 2, TIME MODE deck 1 and 2 */
#define VW_SET(i) vw_table[35 * (i) + 34]
#define VW_CUE(d, i) ((volatile uint32_t *)(uintptr_t)(A_VC_TABLE + VC_DECK * (d) + VC_MEMORY + 16u * (i)))
#define VW_RED (uint16_t)((255 >> 3) << 11 | (72 >> 2) << 5 | 64 >> 3)      /* cdjview_int.h T_MEM */
#define VW_DECK1 (uint16_t)((230 >> 3) << 11 | (235 >> 2) << 5 | 243 >> 3)  /* deckcolor.h, NEUTRAL: the mark of deck 1 */
static volatile int vw_sel;
static int vw_getsel(void *dj) { (void)dj; return vw_sel; }
static void vw_standins(int known)
{
    static const uint32_t C[][2] = { VC_CODE };
    ac_standins();
    map_page(0x142000); map_page(0x143000);
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) W32(C[i][0]) = C[i][1];
    map_page(A_VC_TABLE & ~0xfffu); map_page(A_VC_LENGTH & ~0xfffu);
    static const uint32_t ID[] = { 105, 0x10000001, 0x10000002, 0x10000003, 0x10000004 }, V[] = { 144, 0, 0, 0x101, 0x101 };
    for (int i = 0; i < 5; i++) { vw_table[35 * i] = ID[i]; VW_SET(i) = V[i]; }
    ap_settings[0x164 / 4] = (uint32_t)(uintptr_t)vw_table; ap_settings[0x16c / 4] = 5;
    stub(0x4a698, vw_getsel); W32(0x4a6a0) = 0xe5940000; W32(0x4a6a4) = 0xe3500000;
    if (!known) { W32(0x1428b0) = 0xe3110001u; W32(0x4a6a0) = 0xe5940004u; }      /* the mark of a cue; the Beat FX channel */
}
static int vw_count(const uint16_t *px, uint16_t c, int x, int y, int w, int h) { int n = 0; for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) n += px[j * 800 + i] == c; return n; }

static int views_mode(const char *mode)
{
    static uint16_t a[CV_N], b[CV_N];
    int refused = !strcmp(mode, "views_refused");
    fails = 0; cv_setup(); vw_standins(!refused);
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); jf_play = jf_play2 = 0; cv_stat[0][1] = cv_stat[1][1] = 4; vw_sel = 1;
    for (int d = 0; d < 2; d++) W32(A_VC_LENGTH + 4u * (unsigned)d) = 240000;
    cv_cfg("stacked", "autoplay = on\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(9000); cv_snap(a);
    CV(cv_up(), "VW0 CDJ View is up, stacked");
    /* deck 1's overview: 52 .. 796, its cues in the rows above it */
    VW_CUE(0, 0)[1] = VC_SET; VW_CUE(0, 0)[2] = 120000; VW_CUE(0, 4)[1] = VC_SET; VW_CUE(0, 4)[2] = 180000; cv_play(700); cv_snap(b);
    int red = vw_count(b, VW_RED, 400, 50, 60, 24), red2 = vw_count(b, VW_RED, 590, 50, 50, 24);
    if (refused) CV(cv_differ(a, b, 0, 0, 800, 480, 1) == 0 && CV_LOG("AUTOPLAY_REFUSED the memory cues of the player.s screen: the word at 0x1428b0"), "VW1 the player's cue list is not the known one: no memory cues, the log names the word, the view goes on");
    else CV(red > 3 && red2 > 3 && cv_differ(a, b, 0, 0, 800, 225, 0) == 0, "VW1 two memory cues of deck 1: a red mark in the middle of its song and one at three quarters");
    VW_CUE(0, 4)[1] = 0; cv_play(700); cv_snap(b);
    if (!refused) CV(vw_count(b, VW_RED, 590, 50, 50, 24) == 0 && vw_count(b, VW_RED, 400, 50, 60, 24) > 3, "VW2 one deleted on the player: its mark is gone");
    VW_CUE(0, 0)[1] = 0; cv_play(700); cv_snap(b); CV(cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "VW3 none left: the picture from before");
    vw_sel = 5; cv_play(500); cv_snap(b); { int n = cv_differ(a, b, 60, 458, 540, 22, 1), out = cv_differ(a, b, 0, 458, 800, 22, 0);
      CV(refused ? !n && !out : n > 60 && !out, refused ? "VW4 the call for the Beat FX channel is not stock: no channel" : "VW4 the Beat FX switch goes to MASTER: said in the last line, nothing else changes"); }
    cv_snap(a);
    /* the player's buttons */
    VW_SET(3) = 0x100; cv_play(600); cv_snap(b); { int chip = vw_count(b, VW_DECK1, 560, 459, 240, 20); cv_play(2200); cv_snap(b);
      CV(chip > 500 && cv_differ(a, b, 336, 2, 148, 40, 1) > 60 && cv_differ(a, b, 336, 2, 148, 40, 0) == 0, "VW5 TIME MODE on deck 1: said in its colour in the last line for a moment, then only its time is another one"); }
    VW_SET(3) = 0x101; cv_play(2600); cv_snap(b); CV(cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "VW6 and back");
    VW_SET(1) = 1; cv_play(600); cv_snap(b); { int says = cv_differ(a, b, 500, 458, 300, 22, 1); cv_play(2200); cv_snap(b);
      CV(says > 500 && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "VW7 AUTO CUE on deck 1: the last line says so, then the picture is as before"); }
    VW_SET(0) = 145; cv_play(700); cv_snap(b); CV(cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "VW8 AUTO PLAY goes on, and nobody has a next song: the last line does not promise one"); VW_SET(0) = 144;
    cv_cfg("stacked", "autoplay = on\ncdjview_meter = on\n"); cv_play(1500); cv_snap(b); { int gap = 0; for (int x = 52; x < 796; x++) gap += b[224 * 800 + x] != 0; cv_cfg("stacked", "autoplay = on\n"); cv_play(1500); cv_snap(b);
      CV(gap > 400 && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "VW9 cdjview_meter = on: the phase meter between the decks; off: the picture from before"); }
#if __has_include("../src/mods/browse/browser_info.c")
    { int in, out, wide, off;                                  /* INFO: the box has the layout of the view */
      mk_key(0x0205, 0, 0, 0); cv_play(100); mk_key(0x0205, 0, 2, 0); cv_play(700); cv_snap(b); in = cv_differ(a, b, 4, 44, 792, 187, 1); out = cv_differ(a, b, 4, 44, 792, 187, 0);
      cv_cfg("single", "autoplay = on\n"); cv_play(1500); cv_snap(a); mk_key(0x0205, 0, 0, 0); cv_play(100); mk_key(0x0205, 0, 2, 0); cv_play(700); cv_snap(b); wide = cv_differ(a, b, 4, 44, 792, 93, 1); off = cv_differ(a, b, 4, 44, 792, 93, 0);
      CV(in > 3000 && !out, "VW10 INFO with STACKED: a song above the other over deck 1's waveforms, its title and time and all of deck 2 as before");
      CV(wide > 3000 && !off, "VW11 the layout changes to SINGLE with it open: one box for one song, INFO again takes it away and the picture is whole"); }
#endif
    /* a screenshot with the view up: the picture is saved without the flash, then the whole screen is a little lighter for a moment */
    { static uint16_t dark[CV_N], shot[CV_N]; FILE *f = fopen("/dev/shm/extendrr/vwfb0", "wb"); int lit = 0, most = 0, ms = 0, same = 0; if (f) { fwrite(dark, 2, CV_N, f); fclose(f); }
      cv_cfg("stacked", "autoplay = on\nmenu_rows = on\nbrowse_fb0 = /dev/shm/extendrr/vwfb0\n"); cv_play(1500); cv_snap(a);
      mk_open(); mk_row("Logs and tests", "Screenshot"); cv_play(200); mk_push();
      for (int i = 0; i < 150 && !(lit && ms > 3); i++) { cv_play(20); cv_snap(b); int n = 0, up = 0; for (int k = 100 * 800; k < 140 * 800; k++) { int x = b[k] - a[k]; n += x != 0; if ((b[k] >> 11) - (a[k] >> 11) > up) up = (b[k] >> 11) - (a[k] >> 11); }
          if (CV_LOG("BROWSE_SHOT .* written") && n > 20000) { lit = 1; if (up > most) most = up; } else if (lit) ms++; }
      cv_play(2500); cv_snap(b); f = fopen("/dev/shm/extendrr/shot-1.raw", "rb"); if (f) { same = fread(shot, 2, CV_N, f) == CV_N && cv_differ(a, shot, 0, 0, 800, 480, 1) == 0; fclose(f); }
      CV(same, "VW12 a screenshot over the view: the saved picture is the one from before, nothing of the flash is in it");
      CV(lit && most >= 2 && most <= 8 && cv_differ(a, b, 0, 0, 800, 480, 1) == 0, "VW13 then the screen is a little lighter for a moment, at most a quarter, and as before again"); }
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
