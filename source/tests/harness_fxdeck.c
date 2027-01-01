/* harness_fxdeck.c -- ExtendRR bench: harness mode `fx_decks` (the FX page WITH DECKS, src/mods/beatx/fx_deck.c and fx_pads.c).
 * Included by harness_fx.c, whose player, screen and helpers it uses.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
enum { FD_OURS = 1, FD_COLOR = 2, FD_SNAPS = 3, FD_ROLL = 0, FD_CUT = 5, FD_ECHO = 6 };        /* rows down from BEAT FX: ours, the four COLOR FX, for there are no banks here; and pads of our row */
static int fd_got;                                                   /* what the player got of the last ones */
static void fd_key(unsigned pad, int op) { mk_key(0x4117 + (pad & 3), (pad >> 2) + 1, op, 0); }
static void fd_pad(unsigned pad, int ms) { int n = g_onkey_calls; fd_key(pad, 0); usleep((unsigned)ms * 1000); fd_key(pad, 2); fd_got = g_onkey_calls - n; usleep(350000); }
static int fd_last(const char *name)                                 /* the last thing the page says it took */
{
    char t[200]; snprintf(t, sizeof t, "grep 'FX_PAGE chosen' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q -- 'chosen: %s$'", name); return system(t) == 0;
}
static uint16_t fd_px[CV_N], fd_was[CV_N];
/* the 8 tiles as they are on the screen: a bit for each green one. Over the player's own screen the plane is the page alone, else all 800 x 480 */
static unsigned fd_lit(void)
{
    unsigned lit = 0; usleep(200000); cv_snap(fd_px); int w = (int)ffb_fix.line_length / 2, whole = ffb_var.yres == 480, ox = whole ? 0 : ffb_x, oy = whole ? 0 : ffb_y;      /* where the plane stands: it is a multiple of 8 wide */
    for (int i = 0; i < 8; i++) { int n = 0; for (int y = 320; y < 374; y++) for (int x = 12 + i * 98 + (i > 3 ? 2 : 0); x < 100 + i * 98; x++) { uint16_t p = fd_px[(y - oy) * w + x - ox]; int g = (p >> 5 & 63) * 4; n += g > (p >> 11) * 8 + 40 && g > (p & 31) * 8 + 40; } if (n > 1000) lit |= 1u << i; }
    return lit;
}
static int fd_above(void) { int n = 0; cv_snap(fd_px); for (int i = 0; i < 289 * 800; i++) n += fd_px[i] != 0; return n; }       /* is there a picture over the page */
/* SNAPSHOTS: the player's two calls for a beat loop, with their real first words, and what the player then says of the deck */
static int fd_starts, fd_exits, fd_start_at[2], fd_exit_at[2];
static void fd_loop_at(int d, int n, int den) { uint8_t *p = (uint8_t *)cv_stat[d]; p[PS_FLAGS + 1] = (uint8_t)(n ? PS_LOOP_BIT : 0); p[PS_BEATS] = (uint8_t)n; p[PS_BEATS + 1] = 0; p[PS_BEATS + 2] = (uint8_t)den; p[PS_BEATS + 3] = 0; }
static void fd_loops(int n, int den) { fd_loop_at(0, n, den); }
static int fd_has_loop(int d, int n, int den) { uint8_t *p = (uint8_t *)cv_stat[d]; return (p[PS_FLAGS + 1] & PS_LOOP_BIT) && p[PS_BEATS] == n && p[PS_BEATS + 2] == den; }
static int fd_start(void *dj, int d, const uint16_t *n, int q, int x) { (void)dj; if ((unsigned)d < 2 && q == 1 && !x) { fd_starts++; fd_start_at[d]++; fd_loop_at(d, n[0], n[1]); } return 0; }
static int fd_exit(void *dj, int d, int x) { (void)dj; if ((unsigned)d < 2 && !x) { fd_exits++; fd_exit_at[d]++; fd_loop_at(d, 0, 0); } return 0; }
static void fd_call(uint32_t a, uint32_t w0, void *fn)
{
    int fd[2]; uint32_t *w = (uint32_t *)a; if (pipe(fd)) exit(2);
    if (write(fd[1], w, 4) != 4) map_page(a & ~0xfffu);
    close(fd[0]); close(fd[1]);
    w[0] = w0; w[1] = 0xe1a05001u; w[2] = 0xe8bd0000u | (w0 & 0xffffu); w[3] = 0xe51ff004u; w[4] = (uint32_t)(uintptr_t)fn; __builtin___clear_cache((char *)a, (char *)a + 32);
}
static void fd_player(void) { fd_call(0x46b6c, 0xe92d47f0u, (void *)fd_start); fd_call(0x45f00, 0xe92d41f0u, (void *)fd_exit); }      /* before ExtendRR starts: it looks at them */
static int fd_says(const char *t) { char c[200]; snprintf(c, sizeof c, "grep 'FX_PAGE snapshot' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q -- '%s'", t); return system(c) == 0; }
static void fd_chan(int ch) { fl_chan(ch); fm_mgr[0] = (uint32_t)ch; for (int i = 0; i < 20; i++) fm_blk(); usleep(150000); }      /* CH SELECT at deck 1 or 2, and the player has followed */
static void fd_snaps(void)
{
    cv_cfg("off", "splash = off\nfx_more = off\nfx_page_size = with decks\n"); usleep(1200000); cv_stat[0][1] = 2; fd_loops(0, 0);
    fm_open(); fm_rows(-9); fm_rows(FD_SNAPS); fd_pad(0, 100); CV(!fm_isup() && fd_says("snapshot 1: Nothing is on"), "D30 SNAPSHOTS, nothing is on: a pad keeps nothing and the page says why");
    fm_rows(-9); fd_pad(1, 100); fm_rows(FD_SNAPS); fd_pad(0, 100); CV(fm_isup() && fd_lit() == 1u && fd_says("snapshot 1: Saved: ECHO"), "D31 ECHO on, an empty pad pressed: kept, its tile green, ECHO goes on");
    fd_pad(0, 100); CV(!fm_isup() && !fd_lit() && !fd_got, "D32 again: off, and the player gets nothing of the pad");
    fd_pad(0, 100); CV(fm_isup() && fd_last("ECHO") && fd_lit() == 1u, "D33 again: ECHO is back"); fd_pad(0, 100);
    fm_rows(-9); fd_pad(0, 100); fm_rows(FD_SNAPS); fd_key(0, 0); usleep(600000); int held = fd_last("ECHO") && fm_isup(); fd_key(0, 2); usleep(500000); CV(held && fd_last("DELAY") && fm_isup(), "D34 held over DELAY: ECHO, let go: DELAY as before");
    fd_loops(1, 2); fd_pad(1, 100); CV(fd_says("snapshot 2: Saved: DELAY.*LOOP 1/2") && !fd_starts, "D35 with a loop of half a beat on: both kept, nothing is started");
    fd_pad(1, 100); CV(!fm_isup() && fd_exits == 1, "D36 again: DELAY is off and the player is out of the loop, once"); fd_pad(1, 100); CV(fm_isup() && fd_starts == 1 && !!(((uint8_t *)cv_stat[0])[PS_FLAGS + 1] & PS_LOOP_BIT), "D37 called back: DELAY and the loop, started once with the player's own call");
    /* D38-D39: with CH SELECT on deck 1, a loop on deck 2 is kept as deck 2's: calling the snapshot starts it there, not on deck 1 */
    fd_chan(0); fd_loops(0, 0); fd_loop_at(1, 0, 0);
    fd_starts = fd_exits = 0; fd_start_at[0] = fd_start_at[1] = fd_exit_at[0] = fd_exit_at[1] = 0;
    fd_loop_at(1, 1, 2); fd_pad(2, 100); CV(fd_says("snapshot 3: Saved: DELAY.*LOOP 1/2$"), "D38 a loop on deck 2 while CH SELECT is deck 1: kept, and the deck it came from");
    fd_pad(2, 100); fd_pad(2, 100);
    CV(fd_start_at[1] == 1 && fd_start_at[0] == 0 && fd_has_loop(1, 1, 2) && !fd_has_loop(0, 0, 0), "D39 called back: the loop starts on deck 2, as kept, and deck 1 is untouched");
    /* D40-D41: a snapshot with no loop claims no deck: a loop the DJ made elsewhere stays as it is, and nothing is started */
    fd_loop_at(0, 0, 0); fd_loop_at(1, 0, 0); fd_pad(3, 100); CV(fd_says("snapshot 4: Saved: DELAY") && !fd_says("LOOP"), "D40 no loop on either deck: a snapshot without a loop is kept");
    fd_pad(3, 100);
    fd_starts = fd_exits = 0; fd_start_at[0] = fd_start_at[1] = fd_exit_at[0] = fd_exit_at[1] = 0;
    fd_loop_at(1, 1, 2); fd_pad(3, 100);
    CV(!fd_starts && !fd_exits && fd_has_loop(1, 1, 2) && !fd_has_loop(0, 0, 0), "D41 a snapshot without a loop starts none and leaves the other deck's loop alone");
    /* D42-D43: kept on the deck of CH SELECT, the loop starts on the deck CH SELECT is at when it is called; a loop of the DJ's own outlives every way back */
    fd_pad(3, 100); fd_loop_at(0, 0, 0); fd_loop_at(1, 0, 0); cv_stat[1][1] = 2; fd_chan(0); usleep(1700000);
    fd_loop_at(0, 4, 1); fd_pad(4, 100); int kept = fd_says("snapshot 5: Saved: .*LOOP 4$"); fd_pad(4, 100); fd_chan(1);
    fd_starts = fd_exits = 0; fd_start_at[0] = fd_start_at[1] = 0; fd_pad(4, 100);
    CV(kept && fd_start_at[1] == 1 && !fd_start_at[0] && fd_has_loop(1, 4, 1), "D42 kept with CH SELECT on deck 1, called with CH SELECT on deck 2: the loop starts on deck 2"); fd_pad(4, 100);
    fd_chan(0); usleep(1700000); fd_loop_at(0, 2, 1); fd_loop_at(1, 0, 0); fd_starts = fd_exits = 0;
    for (int i = 0; i < 3; i++) { fd_pad(3, 100); fd_pad(3, 100); }
    CV(!fd_starts && !fd_exits && fd_has_loop(0, 2, 1), "D43 a snapshot without a loop on and off, three times: the DJ's own loop goes on");
    fd_loops(0, 0); fm_rows(-9); fm_open(); fd_loops(0, 0); fd_loop_at(1, 0, 0);
}
static int fd_reason(const char *t) { char c[200]; snprintf(c, sizeof c, "grep 'by its pad' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q -- '%s'", t); return system(c) == 0; }
static int fd_moved(void) { int n = 0; cv_snap(fd_px); for (int i = 0; i < CV_N; i++) n += fd_px[i] != fd_was[i]; return n; }      /* pixels that are not as in fd_was */
/* CUT and ECHO OUT where there is nothing for them; the COLOR knobs; the lights of the COLOR FX buttons. All is off before and after */
static void fd_plain(void)
{
    usleep(300000); fm_rows(FD_OURS); fd_pad(FD_CUT, 100); CV(!fd_got && !fm_isup() && fd_reason("CUT by its pad, nothing is on"), "D6a CUT, nothing is on: nothing happens and the page says why");
    fd_pad(FD_ECHO, 100); CV(!fd_got && !fm_isup() && fd_reason("ECHO OUT by its pad, nothing is on") && cv_says("fx_out", "echo out"), "D6b ECHO OUT the same; it is still what SHIFT + FX ON/OFF does from then on"); usleep(3300000);
    fm_leds(5); fm_news[0] = fm_news[1] = 0; fm_leds(5); CV(W32(0x46d3d4) != 0x248264 && !fm_news[0] && !fm_news[1], "D6c nothing chosen: the lights are the player's, nothing is asked of it");
    fm_rows(FD_COLOR - FD_OURS); fd_pad(2, 100); int on = fm_color[0] == 2 && fm_color[1] == 2, late = fm_lamp[0] == 2; fm_leds(5);
    CV(on && !late && fm_lamp[0] == 2 && fm_lamp[1] == 2 && fm_news[0] == 2 && fm_news[1] == 2, "D6d NOISE by the page: with the next refresh of the lights its button is the chosen one, on both channels; asked twice, then no more");
    cv_snap(fd_was); usleep(400000); int same = fd_moved(); fm_knob[0] = .9f; usleep(400000); int one = fd_moved(); fm_knob[0] = .5f; usleep(400000); int back = fd_moved(); fm_knob[1] = .2f; usleep(400000); int two = fd_moved(); fm_knob[1] = .5f;
    printf("     COLOR: still %d, 1 turned %d, back %d, 2 turned %d\n", same, one, back, two); CV(!same && one > 30 && !back && two > 30, "D6e the page shows where COLOR 1 and COLOR 2 stand");
    fm_rows(FD_OURS - FD_COLOR); fd_pad(FD_ECHO, 100); int stays = fm_color[0] == 2 && fd_reason("ECHO OUT by its pad, only a COLOR FX is on"); fd_pad(FD_CUT, 100); fm_leds(3);
    CV(stays && !fm_color[0] && !fm_color[1] && !fm_lamp[0] && !fm_lamp[1] && !fm_isup(), "D6f ECHO OUT leaves NOISE on and the page says why; CUT ends it, and its light is as the others");
    fm_color[0] = fm_color[1] = 3; fm_news[0] = 0; usleep(300000); fm_leds(5); CV(!fm_news[0], "D6g one switched on with its own button: the light is the player's own business"); fm_color[0] = fm_color[1] = 0; usleep(300000); fm_rows(-FD_OURS);
}
static int fd_all(void)
{
    CV(fm_open() == 0 && fm_page(), "D1 without a word in ExtendRR.txt: the page over the lower part of the screen, the player's own waveforms stay above it");
    fd_pad(0, 100); CV(!fd_got && fd_last("DELAY") && fm_isup() && fd_lit() == 1u, "D2 deck 1's first pad tapped: DELAY is on and its tile green, the player gets nothing of the pad");
    fd_key(1, 0); usleep(150000); int at_once = fd_last("ECHO") && fm_isup(); usleep(500000); fd_key(1, 2); usleep(350000);
    CV(at_once && fm_isup() && fd_last("DELAY") && fd_lit() == 1u, "D3 the second held for 0.65 s: ECHO in DELAY's place at once, let go: DELAY is back");
    fd_pad(1, 100); int on = fm_isup(); fd_pad(1, 100); CV(on && !fm_isup(), "D4 tapped: on, tapped again: off");
    fd_pad(4, 100); fm_rows(FD_OURS); fd_pad(FD_ROLL, 100); int two = fd_last("TRANS+REV ROLL") || fd_last("REV ROLL"); printf("     lit %#x\n", fd_lit()); CV(two && fm_isup(), "D5 SHIFT + TURN: the next eight are on the pads");
    fd_pad(7, 100); CV(!fm_isup() && !fd_lit(), "D6 the last pad there is ALL OFF"); fm_rows(-FD_OURS); fd_plain();
    int n = g_onkey_calls; fd_key(0, 0); usleep(100000); fd_key(4, 0); usleep(100000); fd_key(0, 2); usleep(400000); fd_key(4, 2); usleep(350000);
    CV(g_onkey_calls == n && fm_isup() && fd_last("DELAY+GATE") && fd_lit() == (1u | 1u << 4), "D7 two pads together, both the player's own effects: both stay on, TRANS GATE plays the TRANS");
    fd_pad(4, 100); usleep(300000); fm_all(100, 2); int all = fm_all(60, 1); fd_key(0, 0); usleep(450000); for (int i = 0; i < 24; i++) { mk_key(0x4206, 0, 4, -1); usleep(8000); }
    usleep(200000); fm_all(200, 2); int none = fm_all(100, 0); for (int i = 0; i < 24; i++) { mk_key(0x4206, 0, 4, 1); usleep(8000); } usleep(200000); fm_all(200, 2); int back = fm_all(60, 1);
    fd_key(0, 2); usleep(350000); if (!all || !none || !back) printf("     whole %d, none %d, back %d\n", all, none, back);
    CV(all && none && back && fm_isup() && fd_lit() == 1u && g_onkey_calls == n, "D7b DELAY held and the knob turned: at 0 % the song bit for bit, at 100 % the player's effect bit for bit; it stays on, the player gets nothing of the knob"); fd_pad(0, 100);
    n = g_onkey_calls; fd_key(2, 0); usleep(150000); on = fm_isup(); mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); usleep(400000);
    int shut = !fm_page(); fd_key(2, 2); usleep(350000); CV(on && shut && !fm_isup() && g_onkey_calls == n, "D8 pressed, BACK closes the page, let go: the effect ends, the player gets nothing of it");
    fd_pad(2, 100); CV(fd_got == 2 && !fm_isup(), "D9 the page closed: the pad is the player's, press and release");
    n = g_onkey_calls; fd_key(3, 0); n = g_onkey_calls - n; fm_open(); int m = g_onkey_calls; fd_key(3, 2); usleep(300000); CV(n == 1 && g_onkey_calls - m == 1 && !fm_isup(), "D10 pressed as the player's, the page opens, let go: the player gets both, no effect");
    mk_key(0x4103, 1, 0, 0); fd_pad(0, 60); mk_key(0x4103, 1, 2, 0); CV(!fd_got && !fm_isup(), "D11 SHIFT + a pad on the page: another bank, nothing sounds, and the player gets nothing of it");
    n = g_onkey_calls; fm_press(0x4112, 1); CV(g_onkey_calls - n == 2, "D12 HOT CUE of deck 1 goes to the player");
    fd_pad(0, 60); on = fd_got == 2 && !fm_isup(); fd_pad(4, 100); CV(on && !fd_got && fm_isup(), "D13 and that side's pads too; those of deck 2 are effects still"); fd_pad(4, 100);
    fm_open(); fm_open(); fd_pad(0, 100); CV(!fd_got && fm_isup(), "D14 closed and opened again: all eight are effects"); fd_pad(0, 100);
    fm_open(); cv_cfg("off", "splash = off\nfx_more = off\nfx_pads = off\n"); usleep(1200000); fm_open(); fd_pad(0, 60); CV(fd_got == 2 && !fm_isup() && fm_page(), "D15 fx_pads = off: the page is there, the pads are the player's");
    fm_take(1); CV(fm_isup(), "D16 and the knob works it"); fm_take(0); fm_open();
    cv_cfg("off", "splash = off\nfx_more = off\nfx_page_size = with decks\n"); usleep(1200000); fm_open(); fm_rows(-9); fm_rows(FD_OURS); fd_pad(FD_ROLL, 100); on = fm_isup() && fd_last("REV ROLL"); cv_cfg("off", "splash = off\nfx_more = off\nfx_page_size = with decks\nfx_page = off\n"); usleep(1200000);
    CV(on && !fm_isup(), "D17 fx_page = off while REV ROLL plays: Beat FX is off, not the player's TRANS over the song");
    cv_cfg("off", "splash = off\nfx_more = off\nfx_page_size = with decks\n"); usleep(1200000); fm_open(); fm_rows(-9); fd_pad(0, 100); on = fm_isup() && fd_last("DELAY"); cv_cfg("off", "splash = off\nfx_more = off\nfx_page_size = with decks\nfx_page = off\n"); usleep(1200000);
    CV(on && fm_isup(), "D18 the same while the player's own DELAY plays: it goes on");
    cv_cfg("off", "splash = off\nfx_more = off\nfx_page_size = with decks\n"); usleep(1200000); fm_open(); fm_rows(-9); fm_rows(FD_OURS); fd_pad(7, 100); fm_open();
    fd_snaps();
    cv_cfg("off", "splash = off\nfx_page_size = with decks\n"); usleep(1200000); fm_open(); fm_rows(-9); fm_rows(FD_SNAPS); fd_pad(0, 100); on = fm_isup() && fd_last("SPACE"); fd_pad(0, 100); fm_open();
    CV(on && !fm_isup(), "D19 without a word about fx_more: the seven more are there, BUILD + DROP comes before SNAPSHOTS and its first pad is SPACE");
    static const char *const VIEW[] = { "stacked", "double", "single", "vertical" };
    for (int i = 0; i < 4; i++) {
        char t[120]; cv_cfg(VIEW[i], "splash = off\nfx_more = off\nfx_page_size = with decks\n"); usleep(4500000); cv_snap(fd_was);      /* the way out is named for 3 s */
        fm_open(); int up = fd_above(), page = 0; for (int y = 320; y < 374; y++) page += fd_px[y * 800 + 14] != 0;
        fd_pad(0, 100); unsigned lit = fd_lit(); fd_pad(0, 100); fm_open(); usleep(500000); cv_snap(fd_px);
        int left = cv_differ(fd_was, fd_px, 0, 0, 800, 458, 1);
        snprintf(t, sizeof t, "D2%d CDJ View %s: both decks above, the tiles below, a pad plays one; closed, the picture is as it was", i, VIEW[i]);
        if (up < 20000 || page < 50 || lit != 1u || left > 400) printf("     above %d, tiles %d, lit %#x, left over %d\n", up, page, lit, left);
        CV(up >= 20000 && page >= 50 && lit == 1u && left <= 400, t);
    }
    CV(CV_LOG("CORE_READY"), "M4 core ready"); fm_end();
    return fails ? 1 : 0;
}
