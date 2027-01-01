/* harness_fxspin.c -- ExtendRR bench: harness modes `fx_spin` and `fx_spin_rrfxoff`: BACKSPIN by its pad and by SHIFT + FX ON/OFF, with
 * Beat FX off and on (src/mods/beatx/fx_play.c, beatx.c), and what is left of an effect when all mods go off.
 * Included by harness_fx.c, whose player and helpers it uses, and the pads of harness_fxdeck.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The song is the same on both sides, and the player's own effect adds 0.01 on the left and takes 0.01 on the right: where the two sides differ
 * the player's effect is heard, however little. The blocks go in step with the clock (1.45 ms each), for the page's thread switches by the
 * clock. The player's sound thread follows its FX ON/OFF a block later, and its ECHO rings on for half a second after OFF.
 */
#define FSP_CFG "splash = off\nfx_more = off\nfx_page_size = with decks\n"
enum { FSP_ROLL, FSP_SPIN, FSP_GATE, FSP_FILTER, FSP_CRUSH, FSP_CUT, FSP_ECHO, FSP_OFF };       /* the pads of RHYTHM + DROP */
enum { FSP_BEHIND = 6 };                                              /* so many ms the blocks may be behind the clock, or that try does not count */
static struct { int n, song, own, silent, first, last, after, behind; float leak, step, top, was[2]; } fsp;     /* blocks; first .. last: from the first to the last that is not the song; after: the song since then, with the player's effect still on */
static float fsp_ms(int blocks) { return (float)blocks * 64.f / 44.1f; }
static float fsp_len(void) { return fsp.first < 0 ? 0.f : fsp_ms(fsp.last - fsp.first + 1); }
static void fsp_new(void) { float a = fsp.was[0], b = fsp.was[1]; memset(&fsp, 0, sizeof fsp); fsp.was[0] = a; fsp.was[1] = b; fsp.first = fsp.last = -1; }
static long long fsp_us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000ll + t.tv_nsec / 1000; }
static void fsp_run(int ms)
{
    long long t0 = fsp_us();
    for (int k = 0, all = (int)((float)ms * 44.1f / 64.f); k < all; k++) {
        long long to = t0 + k * 64000000ll / 44100, now = fsp_us(); int quiet = 1, own = 1, what;
        if (now < to) usleep((unsigned)(to - now)); else if ((int)((now - to) / 1000) > fsp.behind) fsp.behind = (int)((now - to) / 1000);
        what = fm_blk();
        for (int i = 0; i < 128; i++) {
            float o = fm_out[i], d = fabsf(o - (i > 1 ? fm_out[i - 2] : fsp.was[i]));
            if (o != 0.f) quiet = 0;
            if (o != fm_in[i] + g_wet[i]) own = 0;
            if (d > fsp.step) fsp.step = d;
            if (fabsf(o) > fsp.top) fsp.top = fabsf(o);
            if ((i & 1) && fabsf(o - fm_out[i - 1]) > fsp.leak) fsp.leak = fabsf(o - fm_out[i - 1]);
        }
        fsp.was[0] = fm_out[126]; fsp.was[1] = fm_out[127];
        if (what) { if (fsp.first < 0) fsp.first = fsp.n; fsp.last = fsp.n; fsp.after = 0; } else { fsp.song++; if (((uint8_t *)fm_obj)[56]) fsp.after++; }
        fsp.own += own; fsp.silent += quiet; fsp.n++;
    }
}
static void fsp_say(const char *what)
{
    printf("     %-34s not the song for %4.0f ms, silent %4.0f ms, largest step %.3f, peak %.3f, the player's effect %.4f, the song with FX still on %3.0f ms, FX %s, behind %d ms\n",
           what, fsp_len(), fsp_ms(fsp.silent), fsp.step, fsp.top, fsp.leak, fsp_ms(fsp.after), fm_isup() ? "ON" : "off", fsp.behind);
}
static void fsp_rows(void) { fm_rows(-9); fm_rows(FD_OURS); }
static void fsp_cfg(const char *more, int ms) { char t[300]; snprintf(t, sizeof t, FSP_CFG "%s", more); cv_cfg("off", t); fsp_run(ms); }
static void fsp_shift(int op) { mk_key(0x4103, 1, (unsigned)op, 0); }
/* BACKSPIN pressed for so long, then on until all is over. by: its pad, or SHIFT + FX ON/OFF. Up to three tries, for a Mac that is busy. fsp_got: what the player got of it */
enum { FSP_PAD, FSP_KEY }; static int fsp_got;
static void fsp_spin(int by, int ms, int rest, const char *what)
{
    for (int i = 0; i < 3; i++) {
        fsp_run(500); fsp_new(); int n = g_onkey_calls;
        if (by == FSP_PAD) fd_key(FSP_SPIN, 0); else { fsp_shift(0); mk_key(0x448b, 0, 0, 0); }
        fsp_run(ms);
        if (by == FSP_PAD) fd_key(FSP_SPIN, 2); else { mk_key(0x448b, 0, 2, 0); fsp_shift(2); }
        fsp_run(rest); fsp_got = g_onkey_calls - n;
        fsp_say(what);
        if (fsp.behind <= FSP_BEHIND || fm_isup()) return;
    }
}
/* from the song to the song: it ran back at up to three times its speed for so many ms, without a jump, nothing of the player's effect was heard, then the song bit for bit while FX was still on, and FX is off */
static int fsp_good(float ms)
{
    return fabsf(fsp_len() - ms) < 4.f && fsp.step > 0.05f && fsp.step < 0.08f && fsp.top < 0.405f && fsp.leak == 0.f && fsp.after > 0 && fsp.last < fsp.n - 100 && !fm_isup();
}
static int fsp_own(int ms) { fm_on(1); fsp_run(5); fsp_new(); fsp_run(ms); int ok = fsp.own == fsp.n && fm_isup(); if (!ok) { fsp_say("the player's effect"); printf("     %d of %d blocks\n", fsp.own, fsp.n); } return ok; }      /* FX ON by hand: the player's effect bit for bit, and nobody switches it off */
static void fsp_out(void) { fm_on(0); fsp_run(800); }                  /* FX OFF by hand, and its ECHO has rung out */
static int fsp_pad_on(int pad) { fd_key((unsigned)pad, 0); fsp_run(80); fd_key((unsigned)pad, 2); fsp_run(300); return fm_isup(); }

static void fsp_from_off(void)
{
    fm_open(); fsp_rows(); fsp_run(2500);
    fsp_spin(FSP_PAD, 80, 1500, "a tap, two beats of 140");
    CV(fsp_good(866) && !fsp_got && CV_LOG("FX_PAGE BACKSPIN with FX off: 857 ms"), "SP1 Beat FX is off, BACKSPIN's pad tapped: the song spins back for two beats (857 ms), then it is there again bit for bit and FX goes off by itself. Nothing of the player's ECHO, no jump");
    CV(fsp_own(1200), "SP2 FX ON by hand after it: the player's ECHO bit for bit, and it stays on");
    fsp_new(); fm_on(0); fsp_run(800); fsp_say("the player's ECHO after OFF"); CV(fsp.leak > 0.015f && fsp_len() > 400 && fsp.last < fsp.n - 100, "SP2b and OFF by hand: it rings on for half a second. So these checks can hear it");
    /* the player refuses: no effect was chosen on the page yet, so it is its own button that has to do it */
    fm_deaf = 1; fsp_new(); fd_key(FSP_SPIN, 0); fsp_run(80); fd_key(FSP_SPIN, 2); fsp_run(1300); fsp_say("FX does not go on"); int same = fsp.song == fsp.n && !fm_isup(); fm_deaf = 0;
    CV(same && fsp_own(1500), "SP3 the player does not switch FX on: the song bit for bit, and after 0.8 s all is forgotten: the next FX ON is the player's ECHO bit for bit and stays on"); fsp_out();
    /* and it does so late: the message thread is busy for 150 ms */
    for (int i = 0; i < 3; i++) {
        fsp_run(500); fsp_new(); g_msg_sleep_ms = 150; fd_key(FSP_SPIN, 0); fsp_run(60); fd_key(FSP_SPIN, 2); fsp_run(200); g_msg_sleep_ms = 0; fsp_run(1500); fsp_say("FX goes on 150 ms late");
        if (fsp.behind <= FSP_BEHIND) break;
    }
    CV(fsp_good(866), "SP4 FX goes on 150 ms after the press: all of the spin is heard, none of it is cut off");
    SETKEY("spin_beats", "1 beat"); fsp_spin(FSP_PAD, 80, 1000, "one beat"); int one = fsp_good(437);
    SETKEY("spin_beats", "4 beats"); fsp_run(2000); fsp_spin(FSP_PAD, 80, 2400, "four beats"); int four = fsp_good(1723); SETKEY("spin_beats", "2 beats"); fsp_run(2000);
    CV(one && four, "SP5 spin_beats = 1 beat: 429 ms, 4 beats: 1714 ms");
    fsp_spin(FSP_PAD, 1500, 500, "held for 1.5 s");
    CV(fabsf(fsp_len() - 1509) < 6 && fsp_ms(fsp.silent) > 620 && fsp.step < 0.08f && fsp.leak == 0.f && fsp.after > 0 && fsp.last < fsp.n - 100 && !fm_isup(), "SP6 held for 1.5 s: silent after the two beats until it is let go, then the song within 8 ms, without a jump, and FX off");
}
static void fsp_ready(void)                                           /* one of ours stands ready */
{
    int on = fsp_pad_on(FSP_CRUSH), off = !fsp_pad_on(FSP_CRUSH); fsp_run(1500);
    fsp_spin(FSP_PAD, 80, 1500, "CRUSH stands ready");
    CV(on && off && fd_last("CRUSH") && fsp_good(866), "SP7 CRUSH stands ready, off: the same spin, and CRUSH is not heard, not after it either");
    on = fsp_pad_on(FSP_CRUSH); fsp_new(); fsp_run(1200); CV(on && fsp.song == 0 && fsp.leak == 0.f && fm_isup(), "SP8 its pad after that: CRUSH plays, and stays on"); fsp_pad_on(FSP_CRUSH); fsp_run(300);
    /* a pad in the middle of the spin: that effect is wanted */
    fsp_new(); fd_key(FSP_SPIN, 0); fsp_run(80); fd_key(FSP_SPIN, 2); fsp_run(200); on = fsp_pad_on(FSP_CRUSH); fsp_new(); fsp_run(1200); fsp_say("CRUSH in the middle of the spin");
    CV(on && fm_isup() && fd_last("CRUSH") && fsp.song == 0 && fsp.leak == 0.f, "SP9 CRUSH, which stood ready, pressed in the middle of the spin: it plays, and stays on"); if (fm_isup()) fsp_pad_on(FSP_CRUSH); fsp_run(300);
    fd_key(FSP_SPIN, 0); fsp_run(80); fd_key(FSP_SPIN, 2); fsp_run(200); on = fsp_pad_on(FSP_GATE); fsp_new(); fsp_run(1200); fsp_say("TRANS GATE in the middle of it");
    CV(on && fm_isup() && fd_last("TRANS GATE") && fsp.silent > 100 && fsp.leak == 0.f, "SP10 another one, TRANS GATE: the same"); if (fm_isup()) fsp_pad_on(FSP_GATE); fsp_run(300);
    on = fsp_pad_on(FSP_ROLL); off = !fsp_pad_on(FSP_ROLL); fsp_run(1500);
    fsp_spin(FSP_PAD, 80, 1500, "REV ROLL stands ready"); CV(on && off && fsp_good(866), "SP11 REV ROLL stands ready, off: the same spin");
}
static void fsp_from_on(void)
{
    int k = 0, ok[2] = { 0, 0 };
    for (; k < 2; k++) {
        if (k) { fsp_rows(); fsp_pad_on(FSP_CRUSH); } else { fm_rows(-9); fsp_pad_on(1); fsp_rows(); }
        fm_color[0] = fm_color[1] = 2; fsp_run(1500);                     /* COLOR FX NOISE beside it */
        fd_key(FSP_SPIN, 0); fsp_run(8); fsp_new(); fsp_run(80); fd_key(FSP_SPIN, 2); fsp_run(1500);
        fsp_say(k ? "CRUSH is on" : "ECHO is on");
        ok[k] = fabsf(fsp_len() - 859) < 12 && fsp.step > 0.05f && fsp.step < 0.08f && fsp.leak == 0.f && fsp.last < fsp.n - 100 && !fm_isup() && !fm_color[0] && !fm_color[1];
        fm_color[0] = fm_color[1] = 0; fm_on(0); fsp_run(800);
    }
    CV(ok[0], "SP12 ECHO of the player and COLOR FX NOISE are on, BACKSPIN's pad tapped: ECHO is gone within 8 ms, the spin, then the song, and all is off");
    CV(ok[1], "SP13 the same with CRUSH");
    int on = fsp_pad_on(FSP_CRUSH); fsp_new(); fsp_run(300); CV(on && fsp.song == 0, "SP13b and CRUSH pressed again plays again"); fsp_pad_on(FSP_CRUSH); fsp_run(300);
}
static void fsp_by_hand(void)                                         /* the DJ's own FX ON/OFF in the middle */
{
    fm_move(1); fsp_run(500);                                         /* the switch stands at ECHO, no effect of the page */
    fsp_new(); fd_key(FSP_SPIN, 0); fsp_run(80); fd_key(FSP_SPIN, 2); fsp_run(300); int on = fm_isup(), got = fm_press(0x448b, 0); fm_on(0); fsp_run(12); int spun = fsp.song < 4; fsp_new(); fsp_run(200); fsp_say("OFF by hand");
    CV(on && spun && got == 2 && fsp.song == fsp.n && !fm_isup(), "SP14 FX pressed OFF by hand in the middle of the spin: the player gets the press, and the song is there within 12 ms");
    CV(fsp_own(1500), "SP15 0.2 s later ON again: the player's ECHO bit for bit, and it stays on"); fsp_out();
}
static void fsp_by_key(void)                                          /* SHIFT + FX ON/OFF, the page closed */
{
    fm_open(); fsp_run(600); CV(!fm_page() && !cv_says("fx_out", "backspin"), "SP16 the page closed. The pad has played a BACKSPIN; how an effect ends stays as it was chosen");
    SETKEY("fx_out", "echo out"); fsp_run(900); fsp_spin(FSP_KEY, 80, 1600, "SHIFT + FX ON/OFF, echo out");
    CV(fsp_good(866) && fsp_got == 2, "SP17 fx_out = echo out, nothing is on: there is nothing to end, so SHIFT + FX ON/OFF is BACKSPIN");
    /* audit 4: pressed a second time while it still spins (two beats), for each way an effect can end */
    { static const char *const WAY[] = { "echo out", "cut" };
      for (int w = 0; w < 2; w++) {
        SETKEY("fx_out", WAY[w]); fsp_run(900); fsp_new(); fsp_shift(0); mk_key(0x448b, 0, 0, 0); fsp_run(80); mk_key(0x448b, 0, 2, 0); fsp_shift(2); fsp_run(220);
        fsp_shift(0); mk_key(0x448b, 0, 0, 0); fsp_run(80); mk_key(0x448b, 0, 2, 0); fsp_shift(2); fsp_run(1600); fsp_say(w ? "twice, cut" : "twice, echo out");
        CV(fsp.step < 0.08f && fsp.leak == 0.f && fsp.last < fsp.n - 100 && !fm_isup(), w ? "SPA2 cut, pressed again in the middle of the spin: no jump" : "SPA1 echo out, pressed again in the middle of the spin: no jump"); fsp_run(600);
      } }
    SETKEY("fx_out", "backspin"); fsp_run(900); fsp_spin(FSP_KEY, 80, 1600, "SHIFT + FX ON/OFF");
    CV(fsp_good(866) && fsp_got == 2, "SP18 fx_out = backspin, nothing is on: the same press spins the song back, FX on and off again by itself; the player gets SHIFT alone");
    fsp_spin(FSP_KEY, 1500, 700, "held for 1.5 s"); CV(fabsf(fsp_len() - 1509) < 6 && fsp_ms(fsp.silent) > 620 && fsp.step < 0.08f && fsp.leak == 0.f && fsp.after > 0 && !fm_isup() && fsp_got == 2, "SP19 held: silent until it is let go");
    fsp_own(300); fsp_new(); fsp_shift(0); mk_key(0x448b, 0, 0, 0); fsp_run(8); fsp_new(); fsp_run(80); mk_key(0x448b, 0, 2, 0); fsp_shift(2); fsp_run(1600); fsp_say("with ECHO on");
    CV(fabsf(fsp_len() - 859) < 12 && fsp.leak == 0.f && fsp.step < 0.08f && fsp.last < fsp.n - 100 && !fm_isup(), "SP20 the same with ECHO on: gone within 8 ms, the spin, the song, FX off"); fsp_run(500);
}
static void fsp_one_state(void)                                       /* fx_out and what is chosen on the page */
{
    SETKEY("fx_out", "cut"); fsp_run(900); fsp_own(300); fsp_shift(0); int n = g_onkey_calls; mk_key(0x448b, 0, 0, 0); n = g_onkey_calls - n; mk_key(0x448b, 0, 2, 0); fsp_shift(2);
    CV(n == 2, "SP21 fx_out = cut in the settings: SHIFT + FX ON/OFF switches off at the press"); fsp_out();
    fm_open(); fsp_rows(); fsp_pad_on(FSP_ECHO); fsp_run(600); CV(cv_says("fx_out", "echo out"), "SP22 ECHO OUT by its pad: the setting says so too");
    fsp_run(1200); CV(cv_says("fx_out", "echo out"), "SP23 and it stays, though the file says cut");
    fm_open(); usleep(300000); n = mk_choose("Decks", "An effect ends by", 1); fsp_run(900);
    fsp_spin(FSP_KEY, 80, 1600, "chosen in the menu"); CV(n && cv_says("fx_out", "backspin") && fsp_good(866) && fsp_got == 2, "SP24 one on in the menu, BACKSPIN: the page has it, SHIFT + FX ON/OFF spins");
}
static void fsp_mods_off(void)                                        /* both SHIFT, or All mods in the menu */
{
    static const struct { int pad; const char *name; } T[2] = { { FSP_CRUSH, "CRUSH" }, { FSP_ROLL, "REV ROLL" } }; int ok[2], on;
    for (int k = 0; k < 2; k++) {
        fm_open(); fsp_rows(); fm_move(1); on = fsp_pad_on(T[k].pad); fsp_run(1300); fsp_new(); fsp_cfg("mods = off\n", 900); fsp_say(T[k].name);
        ok[k] = on && fd_last(T[k].name) && fsp.leak == 0.f && fsp.last < fsp.n - 100 && !fm_isup() && engine_type != 0; fsp_cfg("", 1200); fm_on(0); fsp_run(800);
    }
    CV(ok[0], "SP25 all mods go off while CRUSH of the page plays, the switch is at ECHO: Beat FX is off, the song, nothing of the player's ECHO");
    CV(ok[1], "SP26 the same with REV ROLL of the page");
    on = fsp_own(500); fsp_new(); fsp_cfg("mods = off\n", 900); CV(on && fsp.own == fsp.n && fm_isup(), "SP27 the player's ECHO at the switch, put on by the DJ: it plays on bit for bit"); fsp_cfg("", 1200); CV(fm_isup(), "SP28 and when the mods are back"); fsp_out();
    for (int k = 0; k < 2; k++) {
        on = mk_choose("Effects", "Replace Beat FX", k ? 1 : 2) && pr_log(k ? "BEATX extra Beat FX -> BACKSPIN" : "BEATX extra Beat FX -> REV ROLL", 500);
        fm_move(1); fsp_run(1500); fm_on(1); fsp_run(700); int rings = fm_obj[0] == 0x3ca8f8 + 8; fsp_new(); fsp_cfg("mods = off\n", 900); fsp_say(k ? "the menu's BACKSPIN" : "the menu's REV ROLL");
        ok[k] = on && rings && fsp.leak == 0.f && fsp.step < 0.08f && fsp.last < fsp.n - 100 && !fm_isup(); fm_on(0); fsp_run(600); on = fsp_own(300); fsp_out(); if (!on) ok[k] = 0;
        fsp_cfg("", 1200); if (!k) mk_choose("Effects", "Replace Beat FX", -2);
    }
    CV(ok[0], "SP29 Replace Beat FX = REV ROLL in the menu, on over the player's ECHO, and all mods go off: the song without a jump, Beat FX is off, the ECHO does not ring; FX ON after that is the ECHO bit for bit");
    CV(ok[1], "SP30 the same with BACKSPIN"); mk_choose("Effects", "Replace Beat FX", -1);
    /* in the middle of a spin */
    SETKEY("spin_beats", "4 beats"); fm_open(); fsp_rows(); fsp_run(2500); fd_key(FSP_SPIN, 0); fsp_run(100); on = fm_isup(); fsp_new(); fsp_cfg("spin_beats = 4 beats\nmods = off\n", 600); float step = fsp.step; fsp_new(); fsp_run(300); fsp_say("all mods off in a spin of 1.7 s");
    CV(on && step < 0.08f && fsp.song == fsp.n && !fm_isup(), "SP31 all mods go off in the middle of a spin, the pad still held: the song within 0.6 s, without a jump, and FX off"); fd_key(FSP_SPIN, 2); fsp_run(1500);
    CV(fsp_own(1200), "SP32 and FX ON after that is the player's ECHO, and stays on"); fsp_out(); fsp_cfg("", 1200);
}
static int fsp_all(int rrfxoff)
{
    for (int i = 0; i < 128; i++) g_wet[i] = i & 1 ? -0.01f : 0.01f;
    fm_late = 1; fm_tail = 350;
    if (rrfxoff) {
        /* rrfx = off: the page cannot switch FX itself. SHIFT + FX ON/OFF let go gives the player the press for it, as ever */
        fsp_run(2500); int own = fsp_own(300); fsp_new(); fsp_shift(0); int n = g_onkey_calls; mk_key(0x448b, 0, 0, 0); fsp_run(300); int held = g_onkey_calls - n; n = g_onkey_calls; mk_key(0x448b, 0, 2, 0); n = g_onkey_calls - n; fsp_shift(2);
        CV(own && !held && n == 2, "SR1 rrfx = off, fx_out = backspin, FX is on: the spin while it is held; let go, the player gets one press, FX OFF"); fsp_out();
        fsp_new(); fsp_shift(0); mk_key(0x448b, 0, 0, 0); fsp_run(80); mk_key(0x448b, 0, 2, 0); fsp_shift(2); fsp_run(1200); CV(fsp.song == fsp.n && fsp_own(1200), "SR2 nothing is on: nothing happens, and FX ON after it is the player's"); fsp_out();
    } else { fsp_from_off(); fsp_ready(); fsp_from_on(); fsp_by_hand(); fsp_by_key(); fsp_one_state(); fsp_mods_off(); }
    CV(CV_LOG("CORE_READY"), "M4 core ready"); fm_end();
    return fails ? 1 : 0;
}
