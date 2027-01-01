/* host_eqstyle.h -- ExtendRR: host_eq_test.c's part about the page EQ style (src/mods/mixer/eq_style.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int pg_ok(int full)                       /* one picture of the page: nothing outside its ground, no words over others */
{
    pen(full);
    t_pen.x = 12; t_pen.y = 10; t_pen.w = full ? 776 : 376; t_pen.h = full ? 336 : 252; t_pen.chip_h = full ? 28 : 22;
    for (int i = 0; i < PIC_W * PIC_H; i++) t_px[i] = 0x1111;
    for (int j = 0; j < t_pen.h; j++) for (int i = 0; i < t_pen.w; i++) t_px[(t_pen.y + j) * PIC_W + t_pen.x + i] = 0;
    t_lines = 0; t_out_of = 0; xrr_eqstyle_page.draw(&t_pen);
    for (int j = 0; j < PIC_H; j++) for (int i = 0; i < PIC_W; i++) if (t_px[j * PIC_W + i] != 0x1111 && !(j >= t_pen.y && j < t_pen.y + t_pen.h && i >= t_pen.x && i < t_pen.x + t_pen.w)) return 0;
    return !t_out_of;
}
static void rest(void) { static long t = 1000; for (int i = 0; i < 6; i++) xrr_eqstyle_page.tick(t += 40); }
static void turn_to(int style, int d) { for (int i = 0; i < EQP_N && E.cur != style; i++) xrr_eqstyle_page.turn(d, 0); }      /* never without an end */
static void t_page(void)
{
    const menu_page *g_ = &xrr_eqstyle_page; const char *w[3]; int ok = 1, n = 0; unsigned rnd = 11;
    fresh(); eqset_init(); eqc_start(0, t_cu[0]); eqc_start(0, t_cu[1]); t_style[0] = t_style[1] = EQP_STOCK; t_iso = t_only = t_sets = 0; t_know[0] = t_know[1] = 1; set(0, 128, 128, 128); set(1, 128, 128, 128);
    g_->open(); ok &= pg_ok(1) && said("250 Hz") && said("2200 Hz") && pg_ok(0) && said("250 Hz"); g_->push(); ok &= t_sets == 0;
    for (int i = 0; i < 9; i++) g_->turn(1, 1);
    rest(); ok &= t_sets == 0 && E.cur == EQP_CUSTOM && t_style[0] == EQP_STOCK;
    CHECK(ok, "G1 turning goes through the styles, stops at the ends, and nothing of it is heard");

    g_->push(); ok = t_style[0] == EQP_CUSTOM && t_style[1] == EQP_CUSTOM && E.own && t_sets == 1;
    { float a[5], b[5]; for (int r = 0; r < 256; r += 5) for (int bnd = 0; bnd < 3; bnd++) { eqset_row(EQP_CUSTOM, t_cu[0], bnd, r, a, NULL); eqset_row(EQP_STOCK, NULL, bnd, r, b, NULL); for (int c = 0; c < 5; c++) ok &= fabsf(a[c] - b[c]) < 2e-4f; } }
    CHECK(ok, "G2 OWN, never touched, is the player's own EQ: taking it changes nothing yet");
    g_->turn(-1, 0); g_->turn(-1, 0); ok = t_sets == 1 && pg_ok(1) && said("200 Hz"); rest(); ok &= t_sets == 2 && eqc_value(EQC_LOW, t_cu[0][EQC_LOW]) == 200;
    set(0, 128, 128, 90); rest(); g_->turn(1, 0); rest(); ok &= eqc_value(EQC_HIGH, t_cu[0][EQC_HIGH]) == 2500 && eqc_value(EQC_LOW, t_cu[0][EQC_LOW]) == 200 && eqc_value(EQC_MID, t_cu[0][EQC_MID]) == 900;
    for (int i = 0; i < 40; i++) g_->turn(1, 1);
    rest(); ok &= eqc_value(EQC_HIGH, t_cu[0][EQC_HIGH]) == 6000 && pg_ok(1) && pg_ok(0);
    CHECK(ok, "G3 a border moves with the knob and is heard at rest, once; LOW or HI touched on the mixer picks it; MID stays in the middle; it stops at the ends");
    g_->push(); ok = t_style[0] == EQP_STOCK && t_style[1] == EQP_STOCK; g_->turn(-1, 0); rest(); ok &= t_style[0] == EQP_STOCK; g_->push(); ok &= t_style[0] == EQP_CUSTOM && eqc_value(EQC_HIGH, t_cu[0][EQC_HIGH]) == 5500;
    ok &= g_->back() == 1 && g_->back() == 0; g_->push(); ok &= t_style[0] == EQP_STOCK; g_->push(); ok &= t_style[0] == EQP_CUSTOM;
    CHECK(ok, "G4 one push is always the player's own EQ, the next one brings the style back; a border moved meanwhile is not heard before that");

    g_->back(); g_->deck(0); g_->deck(0); ok = E.who == 2; g_->back(); turn_to(EQP_SUB_, -1); ok &= E.cur == EQP_SUB_;
    g_->push(); ok &= t_style[0] == EQP_CUSTOM && t_style[1] == EQP_SUB_; g_->close(); g_->open(); ok &= E.who == 2 && E.cur == EQP_SUB_ && pg_ok(1) && pg_ok(0); g_->deck(0); ok &= E.who == EQ_BOTH && pg_ok(1) && pg_ok(0);
    CHECK(ok, "G5 a style for one deck; the page opens on the deck shown last while the two differ");
    ok = 1; g_->back(); turn_to(EQP_WIDE_, -1);
    n = t_sets; t_lock = 1; g_->push(); ok &= t_sets == n && pg_ok(1) && begins("Settings are locked."); t_lock = 0; t_no = 1; g_->turn(1, 0); g_->turn(-1, 0); g_->push(); ok &= pg_ok(1) && t_sets == n; t_no = 0;
    t_iso = 1; n = t_cu2; turn_to(EQP_WIDE_, 1); ok &= E.cur == EQP_WIDE_; rest(); ok &= pg_ok(1) && pg_ok(0); g_->push(); ok &= t_iso && t_cu2 == n && t_style[0] == EQP_WIDE_ && t_style[1] == EQP_WIDE_;
    CHECK(ok, "G6 Lock settings and a refusal: nothing changes and it says so; a style taken on ISOLATOR leaves the player on ISOLATOR");

    ok = 1;
    for (int i = 0; i < SOME(400, 40) && ok; i++) {
        rnd = (rnd * 1103515245u + 12345u) & 0x7fffffffu; unsigned q = rnd >> 8;
        if (!(q & 63)) { g_->close(); t_know[0] = q >> 6 & 7 ? 1 : 0; t_iso = q >> 9 & 1; t_only = !(q >> 10 & 7); if (t_only) t_style[0] = t_style[1] = EQP_STOCK; g_->open(); }
        for (int b = 0; b < 3; b++) { rnd = (rnd * 1103515245u + 12345u) & 0x7fffffffu; t_knob[rnd >> 9 & 1][b] = rnd >> 12 & 3 ? (int)(rnd >> 14) % 256 : rnd >> 20 & 1 ? 255 : 0; }
        switch (q >> 14 & 7) { case 0: case 1: case 2: g_->turn(1, 0); break; case 3: g_->turn(-1, 0); break; case 4: g_->push(); break; case 5: g_->back(); break; case 6: g_->deck(0); break; default: rest(); }
        g_->tick(50000 + i * 40); g_->keys(w); ok &= pg_ok((int)(q >> 17 & 1)) && w[0] && w[2];
        if (!ok) printf("  page %d: style %d who %d own %d, %d outside\n", i, E.cur, E.who, E.own, t_out_of);
    }
    CHECK(ok, "G7 any keys and knobs by chance: never a pixel or a letter outside, no words over others, in both menu sizes");
    t_know[0] = t_know[1] = 1; t_only = 0;
}
