/* host_deck3_left.h -- ExtendRR: the left side's fader and knobs as deck 3's, on its screens and in "Show me how", for tests/host_deck3_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#define L_WARN(a, x, y, w, h) ({ int n_ = 0; for (int j_ = (y); j_ < (y) + (h); j_++) for (int i_ = (x); i_ < (x) + (w); i_++) n_ += (a)[j_ * CDJV_W + i_] == T_WARN; n_; })
static int same_in(const uint16_t *a, const uint16_t *b, int x, int y, int w, int h) { for (int j = y; j < y + h; j++) if (memcmp(a + j * CDJV_W + x, b + j * CDJV_W + x, (size_t)w * 2)) return 0; return 1; }
/* the stage with the hands on deck 3, FADER 1 at 700 and deck 3's at 0: it waits */
static void left_stage(int left)
{
    stage(); desk.left = (uint8_t)left; desk.act = 1; desk.d[2].one = 1; desk.d[2].mine = left == 3; desk.d[2].hand = left == 3; desk.d[0].play = 2;
    for (int i = 0; i < 3; i++) desk.d[2].eq[i] = (struct desk_ctl){ 1, 0, 500, 500 };
    desk.d[2].trim = (struct desk_ctl){ 1, 0, 500, 500 }; desk.d[2].fader = (struct desk_ctl){ 1, 0, 0, 0 }; board_rest(&desk); strcpy(desk.next, "In the mix");
}
static void left_side(void)
{
    static struct cdjv_canvas c; struct cdjv_rect r[5]; static uint16_t was[PX]; int ok = 1;
    /* whose hands: the mark on the tab is the same for 1 and 3, in its place */
    static uint16_t tab[2][2][40 * CDJV_W];
    for (int i = 0; i < 2; i++) { left_stage(i ? 3 : 1); desk.d[2].play = 2; desk.d[2].state = desk.d[0].state = DS_PHONES; for (int d = 0; d < 2; d++) { struct cv v = { tab[i][d], 0, 0, CDJV_W, 40, 0 }; struct desk_deck o = desk.d[d * 2]; o.n = 1; memset(tab[i][d], 0, sizeof tab[i][d]); face_tab(&v, 0, 0, 40, 40, &o); } }
    CHECK(!memcmp(tab[0][0], tab[1][1], sizeof tab[0][0]) && !memcmp(tab[0][1], tab[1][0], sizeof tab[0][0]) && memcmp(tab[0][0], tab[0][1], sizeof tab[0][0]), "DL1 the deck in hand has one mark, the same for 1 and for 3, and the other one of the left side has none");
    /* DECK 1/2: three places of the key. In each the large words are the deck of the lit box, the side is small beside them */
    static uint16_t row[4][46 * CDJV_W];
    for (int i = 0; i < 4; i++) { left_stage(i == 2 ? 3 : 1); desk.act = i == 1 ? 2 : 1; desk.row = 1; if (i == 3) desk.back[4] = (struct desk_ctl){ 1, 1, 800, 100 }; struct cv v = { row[i], 0, 0, CDJV_W, 46, 0 }; memset(row[i], 0, sizeof row[i]); face_row(&v, 0, 0, CDJV_W, 46, &desk); }
    int at = 8 + 3 * (46 + 8 + 6) + 8, wide = 0; { char t[] = "DECK 1"; wide = cv_text_w(t, T_KEY); }
    CHECK(!same_in(row[0], row[1], at, 0, wide, 22) && !same_in(row[0], row[2], at, 0, wide, 22) && !same_in(row[1], row[2], at, 0, wide, 22), "DL2 DECK 1/2 on 1, 2 and 3: DECK 1, DECK 2, DECK 3, as the lit box");
    { char t[40]; int right = 1; for (int c4 = 1; c4 <= 4; c4++) { left_stage(1); side_what(t, sizeof t, &desk, c4); right &= !strcmp(t, c4 & 1 ? "LEFT SIDE" : "RIGHT SIDE"); } left_stage(3); side_what(t, sizeof t, &desk, 2); CHECK(right && !strcmp(t, "LEFT SIDE: DECK 3"), "DL2 its side beside it; on 2 while the left side is deck 3's, that"); }
    { static uint16_t nr[46 * CDJV_W]; int ok4 = 1; for (int c4 = 1; c4 <= 4; c4++) for (int wide4 = 0; wide4 < 2; wide4++) { left_stage(c4 == 3 || c4 == 2 ? 3 : 1); desk.act = c4 == 2 ? 2 : 1; desk.decks = 4; if (c4 == 4) { desk.act = 2; desk.side = 1; } const int w4 = wide4 ? CDJV_W : 320; struct cv v = { nr, 0, 0, CDJV_W, 46, 0 }; for (int i = 0; i < 46 * CDJV_W; i++) nr[i] = 0x1234; face_row(&v, 0, 0, w4, 46, &desk); for (int y4 = 0; y4 < 46; y4++) { for (int x4 = w4; x4 < CDJV_W; x4++) ok4 &= nr[y4 * CDJV_W + x4] == 0x1234; ok4 &= nr[y4 * CDJV_W + w4 - 1] == F_REST; } } CHECK(ok4, "DL2 four decks, wide and narrow: no letter runs out of the row"); }
    static uint16_t sr[STRIP_H * CDJV_W]; left_stage(3); { struct cv v = { sr, 0, 0, CDJV_W, STRIP_H, 0 }; face_row(&v, 0, 0, STRIP_W, STRIP_H, &desk); } int low = 0, gap = 0;
    for (int i = 0; i < 4; i++) for (int xx = at; xx < CDJV_W; xx++) low += row[i][45 * CDJV_W + xx] != F_REST; for (int xx = 180; xx < STRIP_W; xx++) low += sr[(STRIP_H - 1) * CDJV_W + xx] != F_REST;
    for (int y = 20; y < 32; y++) { int any = 0; for (int i = 0; i < 4; i++) for (int xx = at; xx < at + wide; xx++) any |= row[i][y * CDJV_W + xx] != F_REST; gap += !any; }
    CHECK(!low && gap >= 2, "DL2 no letter is cut at the row's lower edge (%d px), and there is air between the two lines (%d)", low, gap);
    left_stage(3); CHECK(!strcmp(left_what(&desk), "In the mix"), "DL3 the hands go to 3: the next step"); desk.next[0] = 0; CHECK(!strcmp(left_what(&desk), "FADER 1, EQ 1, TRIM 1"), "DL3 or, if there is none, which controls are its own now");
    left_stage(1); desk.next[0] = 0; desk.back[4] = (struct desk_ctl){ 1, 1, 800, 100 }; int up = !strcmp(left_what(&desk), "FADER 1: raise it to the level of deck 1"); desk.back[4].real = 900; CHECK(up && !strcmp(left_what(&desk), "FADER 1: lower it to the level of deck 1"), "DL3 back on 1 with the fader somewhere else: which way it has to go");
    /* a control that waits: where it has to go and where the hand has it */
    left_stage(3); face_small(&(struct cv){ memset(p, 0, sizeof p), 0, 0, CDJV_W, CDJV_H, 0 }, 100, 100, 300, &desk.d[2]); int none = L_WARN(p, 100, 100, 300, 32); memcpy(was, p, sizeof was);
    desk.d[2].fader = (struct desk_ctl){ 1, 1, 0, 700 }; desk.d[2].eq[DESK_LOW] = (struct desk_ctl){ 1, 1, 500, 100 }; face_small(&(struct cv){ memset(p, 0, sizeof p), 0, 0, CDJV_W, CDJV_H, 0 }, 100, 100, 300, &desk.d[2]);
    CHECK(!none && L_WARN(p, 222, 100, 160, 32) > 40 && L_WARN(p, 176, 100, 34, 32) > 30 && !L_WARN(p, 100, 100, 70, 32), "DL4 beside deck 3's line: FADER 1 and LOW 1 wait, each with two marks, HI and MID do not");
    /* the mixer, and its small changes */
    memset(p, 0, sizeof p); memset(q, 0, sizeof q);
    left_stage(3); desk.d[2].way = 2; mixer_draw(p, &desk, NULL, r); int m0 = L_WARN(p, 0, MIXER_HEAD + 2 * MIXER_ROW, MIXER_W, MIXER_ROW); struct desk k0 = desk; desk.d[2].fader = (struct desk_ctl){ 1, 1, 0, 700 }; desk.d[2].trim = (struct desk_ctl){ 1, 1, 500, 380 }; mixer_draw(p, &desk, &k0, r); mixer_draw(q, &desk, NULL, r);
    CHECK(!m0 && L_WARN(p, 0, MIXER_HEAD + 2 * MIXER_ROW, MIXER_W, MIXER_ROW) > 40 && !differ(p, q), "DL5 the mixer: the hand's place is on deck 3's volume; only what moved is drawn anew");
    k0 = desk; left_stage(1); board_back(&desk); mixer_draw(p, &desk, &k0, r); mixer_draw(q, &desk, NULL, r); ok = !differ(p, q); k0 = desk; desk.back[4] = (struct desk_ctl){ 1, 1, 800, 100 }; desk.back[3] = (struct desk_ctl){ 1, 1, 500, 900 }; board_back(&desk); mixer_draw(p, &desk, &k0, r); mixer_draw(q, &desk, NULL, r);
    CHECK(ok && !differ(p, q) && L_WARN(p, 0, MIXER_HEAD, MIXER_W, MIXER_ROW) > 40, "DL6 the hands go back: deck 1's own fader waits in its row");
    /* nothing runs out of its strip, whatever is turned */
    ok = 1; for (int mine = 0; mine < 2; mine++) for (int f = 0; f < 3; f++) for (int v = 0; v <= 1000; v += 125) {
        left_stage(mine ? 3 : 1); for (int i = 0; i < 3; i++) desk.d[2].eq[i] = (struct desk_ctl){ (uint8_t)(mine || i != DESK_MID), (uint8_t)f, (int16_t)v, (int16_t)(1000 - v) }; desk.d[2].trim = (struct desk_ctl){ 1, (uint8_t)(f == 1), (int16_t)v, (int16_t)(1000 - v) }; desk.d[2].fader = (struct desk_ctl){ 1, (uint8_t)(f == 1), (int16_t)v, (int16_t)(1000 - v) };
        mixer_draw(p, &desk, NULL, r); for (int y = MIXER_HEAD; y < mixer_h(3) - MIXER_FOOT; y++) { int in_ = 1; static const int16_t GAP[] = { 42, 230, 256, 632, 636, 790 }; for (int g = 0; g < 6; g++) in_ &= p[y * CDJV_W + GAP[g]] == T_BG || p[y * CDJV_W + GAP[g]] == F_LINE; if (!in_ && ok) printf("     mine %d pick %d at %d, line %d\n", mine, f, v, y); ok &= in_; } } CHECK(ok, "DL7 every place of every control: nothing over the edge of its strip");
    (void)c;
}
/* the lesson with FADER 1 */
static void left_teach(void)
{
    struct teach t; int ok = 1, apart = 1;
    stage(); for (int step = 0; step < TEACH_STEPS; step++) for (int wait = 0; wait < TW_WAITS; wait++) for (int done = 0; done < 2; done++) {
        t = (struct teach){ (uint8_t)step, (uint8_t)done, 0, (uint8_t)wait, 0, 1 }; teach_draw(p, &t, &desk, NULL); for (int y = 41; y < CDJV_H; y++) if (p[y * CDJV_W + CDJV_W - 1] != p[y * CDJV_W + CDJV_W - 2]) ok = 0;
        if (!wait && !done) { t.one = 0; teach_draw(q, &t, &desk, NULL); int other = differ(p, q); apart &= step >= TEACH_FADER ? other > 1000 : !other; }
    }
    CHECK(ok && apart, "DL8 Show me how with FADER 1: its steps are FADER 1 and LOW 1, the ones before are the same");
    struct teach_in *i = &ti; memset(i, 0, sizeof *i); i->ms = 5000; i->one = 1; i->x = DC_X_PLAYS; i->xf = DC_XF_LOCKED; i->mixing = 200; i->level = 500; i->cue = 1; i->time = DC_T_IN; i->picks = -1; teach_begin(&run, i->ms);
    go(30000); CHECK(run.t.step == TEACH_FADER && run.t.wait == TW_DOWN && run.t.one, "DL9 to the fader; it stands somewhere: first all the way down");
    i->side = -1; go(300); CHECK(run.t.wait == TW_SIDE, "DL9 the hands are on deck 1: first DECK 1/2"); i->side = 0; i->xf = DC_XF_OPEN; go(300); CHECK(run.t.wait == TW_YOU && !run.t.done, "DL9 it is down: now up"); i->pct = 70; go(4000);
    CHECK(run.t.step == TEACH_BASS && run.t.wait == TW_LEFT, "DL9 the bass: the song has it already, so it wants to be turned off once, whatever MIC EQ says"); i->low = -100; go(300); CHECK(run.t.wait == TW_YOU && !run.t.done, "DL9 off: now back"); i->low = 0; go(4000); CHECK(run.t.step == TEACH_OUT, "DL9 it is back");
    i->pct = 0; go(4000); CHECK(run.t.step == TEACH_BACK, "DL9 out of the mix"); i->side = -1; CHECK(go(5000) && !run.on, "DL9 the hands on deck 1: all done");
}
