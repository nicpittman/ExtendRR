/* host_deck3_hands.h -- ExtendRR: which deck is in hand, and the one that sounds without being in it, on every screen of deck 3; for
 * tests/host_deck3_test.c. From an evening on a player: hands on deck 3, all faders down, all CUE off, and one song still in the room.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
/* the longest unbroken line of one colour in a row: a number's tile is 40 wide, a deck's outline 260 and more */
static int run_of(const uint16_t *a, uint16_t c, int y0, int y1) { int best = 0; for (int y = y0; y < y1; y++) for (int x = 0, n = 0; x < CDJV_W; x++) { n = a[y * CDJV_W + x] == c ? n + 1 : 0; if (n > best) best = n; } return best; }
static int count_of(const uint16_t *a, uint16_t c, int y0, int y1) { int n = 0; for (int i = y0 * CDJV_W; i < y1 * CDJV_W; i++) n += a[i] == c; return n; }
static const char *edits(char *o, unsigned n, const struct desk_moves *s)
{
    *o = 0; for (int i = 0; i < s->n; i++) { const struct desk_move *m = &s->m[i]; const int side = m->what == DM_CROSS || m->what < DM_FADER; unsigned at = (unsigned)strlen(o); snprintf(o + at, n - at, m->done ? "%s(%s%s%s)" : "%s%s%s%s", i ? ", " : "", board_move_name(m->what), m->done ? " " : side ? m->up ? " right " : " left " : m->up ? " up " : " down ", m->to); }
    return o;
}
static void hands_all(void)
{
    static const char *const NAME[] = { "STACKED", "DOUBLE", "SINGLE", "VERTICAL" }; static const uint8_t LAY[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_SINGLE, CDJV_VERTICAL }; char t[16]; uint16_t ink;
    /* one number is light, and it is the deck one is on */
    int ok = 1; for (int i = 0; i < 3; i++) { stage(); desk.d[2].state = DS_AIR; hands(i == 2 ? 3 : 1, i == 1 ? 2 : 1, 0, 0); for (int d = 0; d < 3; d++) ok &= (face_tile(&desk.d[d], &ink) == F_LIGHT) == (d == i) && desk.d[d].chosen == (d == i); }
    CHECK(ok, "DH1 three decks play: one number is light, the one DECK 1/2 or VINYL has chosen, for 1, 2 and 3");
    for (int l = 0; l < 4; l++) for (int classic = 0; classic < 2; classic++) {
        int line[3], red[2], warn[2], big; const uint32_t x = classic ? CDJV_X_CLASSIC : CDJV_X_BARS; ok = 1;
        for (int i = 0; i < 3; i++) { stage(); s.layout = LAY[l]; s.extra = x; big = i; hands(i == 2 ? 3 : 1, i == 1 ? 2 : 1, 0, 0); memset(a.priv, 0, sizeof a.priv); three_draw(&s, &three, &desk, big, &a); line[i] = run_of(a.px, F_LIGHT, 0, 434); ok &= line[i] >= 260; memcpy(i ? q : p, a.px, sizeof a.px); if (i) ok &= differ(p, q) > 1000; }
        stage(); s.layout = LAY[l]; s.extra = x; desk.left = 0; for (int d = 0; d < 3; d++) desk.d[d].hand = 0; board_rest(&desk); memset(a.priv, 0, sizeof a.priv); three_draw(&s, &three, &desk, 0, &a); ok &= run_of(a.px, F_LIGHT, 0, 434) < 200;
        CHECK(ok, "DH2 %s%s: a white line all around the deck one is on: %d, %d, %d px long; none while nobody is on one", NAME[l], classic ? ", classic" : "", line[0], line[1], line[2]);
        for (int i = 0; i < 2; i++) {            /* the hands on 3, deck 1 at 80 %: with FADER 1 up and down */
            stage(); s.layout = LAY[l]; s.extra = x; desk.d[2].state = DS_READY; desk.d[2].play = 1; hands(3, 1, 80, i); memset(a.priv, 0, sizeof a.priv); three_draw(&s, &three, &desk, 2, &a); warn[i] = count_of(a.px, T_WARN, 0, 434);
            memcpy(p, a.px, sizeof a.px); hands(3, 1, 0, 0); memset(a.priv, 0, sizeof a.priv); three_draw(&s, &three, &desk, 2, &a); red[i] = count_of(p, T_END, 0, 434) - count_of(a.px, T_END, 0, 434);
        }
        CHECK(!red[0] && !red[1] && warn[1] > warn[0] + 100, "DH3 %s%s: deck 1 sounds and is not in hand: ON AIR as on any deck, no figure (%d px more), VINYL: TAKE IT beside it, amber once the fader in the hand is down (%d against %d)", NAME[l], classic ? ", classic" : "", red[0], warn[1], warn[0]);
    }
    stage(); hands(3, 1, 80, 1); CHECK(!strcmp(desk_word(&desk.d[0], t), "ON AIR"), "DH4 in words, without a figure that only means that its fader is not in the hand: %s", desk_word(&desk.d[0], t)); hands(3, 1, 0, 0); CHECK(!strcmp(desk_word(&desk.d[0], t), "ON AIR"), "DH4 with nothing of that: %s", desk_word(&desk.d[0], t));
    /* the strip on the stock screen and the line over a list have no picture of deck 1 */
    static struct cdjv_peaks pk; int end[3], say[3];
    for (int i = 0; i < 3; i++) { stage(); desk.d[2].fader.pick = 0; hands(3, 1, i ? 80 : 0, i == 2); strcpy(desk.next, "Press PLAY on the left side: in sync with MASTER (1)"); memset(p, 0, sizeof p); strip_draw(p, 0, 0, STRIP_HEAD, &s, &three, &desk, &pk); end[i] = count_of(p, T_END, STRIP_H - 18, STRIP_H); say[i] = count_of(p, T_WARN, STRIP_H - 18, STRIP_H); }
    CHECK(!end[0] && end[1] > 600 && end[2] == end[1] && !say[1], "DH5 the strip: 1 ON AIR 80 %% at the end of its line, and the next step beside it still fits");
    stage(); desk.d[2].fader.pick = 0; hands(3, 1, 80, 1); strcpy(desk.next, "Its bass is off. MIC on OFF, then turn up MIC EQ LOW"); memset(p, 0, sizeof p); strip_draw(p, 0, 0, STRIP_HEAD, &s, &three, &desk, &pk); CHECK(count_of(p, T_WARN, STRIP_H - 18, STRIP_H) > 100, "DH5 a longer one gives its place to: VINYL takes deck 1");
    /* MOVE TO MATCH, after the hands changed deck: what stands elsewhere, the way and the goal */
    char o[120]; stage(); set_back_stage(3, 0); CHECK(desk.set.deck == 3 && desk.set.left == 3 && !strcmp(edits(o, sizeof o, &desk.set), "FADER up 60 %, LOW left -20, HI left 0"), "DH6 hands on 3, what the room hears first: %s", o);
    set_back_stage(1, 0); CHECK(desk.set.deck == 1 && desk.set.left == 5 && !strcmp(edits(o, sizeof o, &desk.set), "FADER up 80 %, LOW left OFF, HI left 0, TRIM right +12, TEMPO down +1.6 %"), "DH6 back on 1: %s", o);
    set_back_stage(3, 1 + DM_LOW); CHECK(desk.set.m[1].stir && !desk.set.m[0].stir, "DH6 LOW 1 is moved and does nothing: its box stands out");
    desk.d[2].eq[DESK_LOW].pick = 0; desk.d[2].fader.pick = 0; desk.stir = 0; board_rest(&desk); CHECK(desk.set.left == 1 && !strcmp(edits(o, sizeof o, &desk.set), "(FADER 60 %), (LOW -20), HI left 0"), "DH6 what is back is dim and keeps its place: %s", o);
    desk.d[2].eq[DESK_HI].pick = 0; board_rest(&desk); CHECK(!desk.set.n, "DH6 nothing left: no list"); board_rest(&desk); CHECK(!desk.set.n, "DH6 and it does not come again by itself");
    set_back_stage(3, 0); desk.left = 1; desk.d[2].mine = desk.d[2].hand = 0; board_rest(&desk); CHECK(!desk.set.n, "DH6 the hands go back to deck 1, which has all it needs: nothing of deck 3's list stays");
    stage(); desk.d[2].fader = (struct desk_ctl){ 1, 1, 0, 700 }; desk.d[2].one = 1; hands(3, 1, 0, 0); CHECK(!strcmp(edits(o, sizeof o, &desk.set), "FADER down DOWN"), "DH6 a new song on 3: %s", o);
    desk.d[2].one = 0; memset(&desk.set, 0, sizeof desk.set); board_rest(&desk); CHECK(!strcmp(edits(o, sizeof o, &desk.set), "CROSSFADER left LEFT"), "DH6 its volume on the CROSSFADER: %s", o); desk.d[2].right = 1; board_rest(&desk); CHECK(!strcmp(edits(o, sizeof o, &desk.set), "CROSSFADER right RIGHT"), "DH6 silent on the right: %s", o);
    desk.d[2].state = DS_EMPTY; board_rest(&desk); CHECK(!desk.set.n, "DH6 no song on 3: the next step is a song, not a list");
    /* the line: everything has room, nothing jumps, a small one says how many more there are */
    for (int wide = 0; wide < 2; wide++) {
        int ok = 1, wd = wide ? 800 : 536, hh = wide ? 22 : 19, moved = 0; strcpy(desk.next, "Press PLAY on the left side: in sync with MASTER (1)");
        for (int all = 0; all < 2; all++) for (int n = 0; n <= 5; n++) {
            set_back_stage(1, 0); if (all) desk.back[2] = (struct desk_ctl){ 1, 1, 880, 500 }, board_rest(&desk); memset(p, 0, sizeof p); struct cv v1 = { p, 0, 0, CDJV_W, CDJV_H, 0 }; face_next(&v1, 0, 100, wd, hh, &desk);
            for (int y = 90; y < 140; y++) for (int x = 0; x < CDJV_W; x++) if ((y < 100 || y >= 100 + hh || x >= wd) && p[y * CDJV_W + x]) ok = 0;
            static const int GO[] = { 4, 3, 2, 1, 0 }; for (int i = 0; i < n && i < 4; i++) desk.back[GO[i]] = (struct desk_ctl){ 0 }; board_rest(&desk); memset(q, 0, sizeof q); struct cv v2 = { q, 0, 0, CDJV_W, CDJV_H, 0 }; face_next(&v2, 0, 100, wd, hh, &desk);
            int l1 = 0, l2 = 0; for (int x = 0; x < wd; x++) { if (p[100 * CDJV_W + x] == F_LINE) l1 += x; if (q[100 * CDJV_W + x] == F_LINE) l2 += x; } if (l1 != l2) moved++;          /* the boxes' upper edges */
        }
        CHECK(ok && !moved, "DH6 the line, %d px wide: nothing runs out of it, and no box moves while the others are done", wd);
    }
    /* full and white: what each deck has. Empty and amber: where the control on the unit stands, once, on the deck in hand, until they meet (note 163) */
    struct cdjv_rect rr[5]; for (int in = 0; in < 2; in++) {
        set_back_stage(in ? 1 : 3, 0); desk.d[2].way = 2; desk.d[2].state = DS_PHONES; if (in) board_back(&desk); board_rest(&desk); const int hand = in ? 0 : 2, rest = 2 - hand; int amber[2] = { 0, 0 }; mixer_draw(p, &desk, NULL, rr);
        for (int y = 0; y < MIXER_ROW; y++) for (int x = 0; x < MIXER_W; x++) { amber[0] += p[(MIXER_HEAD + hand * MIXER_ROW + y) * CDJV_W + x] == T_WARN; amber[1] += p[(MIXER_HEAD + rest * MIXER_ROW + y) * CDJV_W + x] == T_WARN; }
        CHECK(amber[0] > 40 && !amber[1] && !desk.d[rest].fader.pick, "DH7 deck %d in hand: the outline is on its volume (%d px) and nothing of the kind on deck %d", hand + 1, amber[0], rest + 1);
    }
    memset(desk.back, 0, sizeof desk.back); desk.tempo.pick = 0; for (int i = 0; i < 3; i++) desk.d[0].eq[i].pick = 0; desk.d[0].trim.pick = desk.d[0].fader.pick = 0; memset(&desk.set, 0, sizeof desk.set); board_rest(&desk); mixer_draw(p, &desk, NULL, rr);
    CHECK(!count_of(p, T_WARN, 0, mixer_h(3)), "DH7 all of it back: no amber left");
    /* two to four decks: rows alike, in their order */
    for (int n = 2; n <= 4; n++) for (int in = 1; in <= n; in++) {
        set_back_stage(in == 3 ? 3 : 1, 0); desk.d[3] = desk.d[2]; desk.d[3].n = 4; desk.d[3].mine = in == 4; desk.d[3].fader.pick = 0; for (int i = 0; i < 3; i++) desk.d[3].eq[i].pick = 0; desk.decks = (uint8_t)n; desk.act = desk_side(in) + 1; desk.right = in == 4 ? 4 : 2; board_rest(&desk); memset(p, 0, sizeof p); mixer_draw(p, &desk, NULL, rr);
        int gap = 0, lit = 0, light = 0; for (int y = 0; y < CDJV_H; y++) for (int x = 0; x < CDJV_W; x++) gap += (x >= MIXER_W || y >= mixer_h(n)) && p[y * CDJV_W + x] != 0;
        for (int i = 0; i < n; i++) { const int on = p[(MIXER_HEAD + i * MIXER_ROW + 6) * CDJV_W + 7] == F_LIGHT; lit += on; if (on) light = i + 1; }
        CHECK(!gap && lit == 1 && light == in && desk.d[in - 1].chosen && !desk.d[in - 1].rest && ((in + 1) % 4 >= n || desk.d[(in + 1) % 4].rest), "DH8 the mixer with %d decks, deck %d in hand: that one is light, the other one of its side rests, nothing beside the panel (%d px, %d light)", n, in, gap, lit);
    }
    memset(&desk, 0, sizeof desk);
    /* what changes one after the other gives the same picture as drawn anew: the deck in hand, ON AIR, the wheel's word and large letters under the decks, for three and four */
    for (int n = 3; n <= 4; n++) {
        int bad = 0, copied = 0; static struct cdjv_deck both[2]; static struct cdjv_canvas anew; static uint16_t scr[CDJV_W * CDJV_H];
        for (int l = 0; l < 5; l++) {
            stage(); both[0] = both[1] = three; s.layout = l < 4 ? LAY[l] : CDJV_DJ; desk.decks = (uint8_t)n; desk.d[3] = desk.d[2]; desk.d[3].n = 4; memset(a.priv, 0, sizeof a.priv);
            for (int i = 0; i < 24; i++) {
                const int in = i % 7 < 3 ? 3 : i % 3 + 1; desk.jog = (uint8_t)(i / 2 % 2 + 1); desk.care = i % 5 == 4; strcpy(desk.next, i % 5 > 2 ? "Push the CROSSFADER" : "Pick a song"); hands(in == 3 ? 3 : 1, in == 2 ? 2 : 1, i % 4 == 1 ? 80 : 0, i % 8 == 1);
                three_draw(&s, both, &desk, 0, &a); for (int r = 0; r < a.nrects; r++) for (int y = a.rect[r].y; y < a.rect[r].y + a.rect[r].h; y++) memcpy(scr + y * CDJV_W + a.rect[r].x, a.px + y * CDJV_W + a.rect[r].x, (size_t)a.rect[r].w * 2);
                memset(anew.priv, 0, sizeof anew.priv); three_draw(&s, both, &desk, 0, &anew); bad += memcmp(a.px, anew.px, sizeof a.px) != 0; copied += memcmp(a.px, scr, sizeof scr) != 0;
            }
        }
        CHECK(!bad && !copied, "DH9 %d decks, five layouts, 120 changes: as drawn anew (%d are not), and all of it is copied to the screen (%d are not)", n, bad, copied);
    }
    memset(&desk, 0, sizeof desk);
    stage(); hands(3, 1, 80, 1); desk.care = 1; memset(p, 0, sizeof p); strip_draw(p, 0, 0, STRIP_HEAD, &s, &three, &desk, &pk); CHECK(!count_of(p, T_END, STRIP_H - 18, STRIP_H), "DH5 a warning has the whole line");
}
