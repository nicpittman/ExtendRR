/* host_deck3_meter.h -- ExtendRR, part of host_deck3_test.c: the phase meter with a row for each deck, and the picture with two to four decks (dc_three.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static const char *const MT_NAME[] = { "STACKED", "DOUBLE", "SINGLE", "VERTICAL" }; static const uint8_t MT_LAY[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_SINGLE, CDJV_VERTICAL };
static struct cdjv_deck mt_song[2];
static struct cdjv_rect mt_at(int lay, int n, int i)          /* the meter at deck i, as place_of() has it */
{
    const int w = (798 - 6 * (n - 1)) / n, x = 1 + i * (w + 6), H = 435 / n;
    if (lay == CDJV_STACKED) return (struct cdjv_rect){ 600, (int16_t)(i * H + H - (n > 3 ? 31 : 43)), 200, (int16_t)(n > 3 ? 26 : 22) };
    if (lay == CDJV_DOUBLE) return (struct cdjv_rect){ (int16_t)x, 348, (int16_t)w, (int16_t)(n > 3 ? 15 : 11) };
    return lay == CDJV_VERTICAL ? (struct cdjv_rect){ (int16_t)x, 332, (int16_t)w, 16 } : (struct cdjv_rect){ 4, 156, 792, 15 };
}
static int mt_row(const struct cdjv_rect *r, int n, int d, uint16_t c)          /* pixels of c in deck d's row */
{
    const int gap = r->h >= n * 4 + (n - 1) * 2 ? 2 : 1, h = (r->h - (n - 1) * gap) / n; return sg_ink(r->x, r->y + d * (h + gap), r->w, h, c);
}
static void mt_stage(int lay, int n)          /* deck 1 is MASTER, all on their beat, deck n is in hand */
{
    stage(); s.layout = (uint8_t)lay; s.extra |= CDJV_X_METER; mt_song[0] = three; song(&mt_song[1], 2, "Low Tide"); desk.decks = (uint8_t)n; desk.d[3] = desk.d[2]; desk.d[3].n = 4;
    for (int i = 0; i < 4; i++) { struct cdjv_deck *d = i < 2 ? &s.deck[i] : &mt_song[i - 2]; d->have |= CDJV_MASTER; d->master = i == 0; d->pos_smp = (uint32_t)((uint64_t)(16 + i * 4) * 60000 * 441 / 1260); desk.d[i].hand = i == n - 1; desk.d[i].chosen = 0; }
    memset(a.priv, 0, sizeof a.priv);
}
static void mt_draw(int times) { for (int i = 0; i < times; i++) three_draw(&s, mt_song, &desk, 0, &a); }
static int mt_all(int lay, int n, int d, uint16_t c) { int k = 0, m = lay == CDJV_SINGLE ? 1 : n; for (int i = 0; i < m; i++) { const struct cdjv_rect r = mt_at(lay, n, i); k += mt_row(&r, n, d, c) >= r.w / 4 - 12; } return k == m; }          /* at every deck */
/* a deck in SYNC on its beat is never red, not for one picture: in a loop, at a jump, at CUE and at a start, with 20 and with 10 pictures a second. d: 1 = deck 2, 2 = deck 3, 0 = the MASTER itself loops */
static int mt_plays(int lay, int d, int every, int x32, int jump, int late)          /* -> pictures with red in them, of 120. jump: beats, at picture 40, 80 ..; late: its place stands still for so many ms there, and it goes on where it would be */
{
    const uint32_t beat = 60000 * 441 / 1260; struct cdjv_deck *k = d < 2 ? &s.deck[d] : &mt_song[0]; const uint32_t in = 32 * beat, len = beat * (uint32_t)x32 / 32; int red = 0; uint32_t t = 0, moved = 0;
    mt_stage(lay, 3); s.ms = 5000;
    if (x32) { k->have |= CDJV_LOOP | CDJV_LOOP_PTS | CDJV_LOOP_BEATS; k->loop_active = 1; k->loop_in_smp = in; k->loop_out_smp = in + len; k->loop_beats_x32 = (uint32_t)x32; }
    for (int i = 0; i < 120; i++, t += (uint32_t)every, s.ms += (uint32_t)every) {
        const uint32_t at = 24 * beat + t * 441 / 10; if (jump && i && i % 40 == 0) moved += (uint32_t)jump * beat;
        for (int n = 0; n < 3; n++) (n < 2 ? &s.deck[n] : &mt_song[0])->pos_smp = at + (uint32_t)n * 4 * beat;
        if (x32) { const uint32_t p = at + (uint32_t)d * 4 * beat; k->pos_smp = p < in ? p : in + (p - in) % len; }
        const int since = (i % 40) * every; if (jump || late) { k->playing = 1; k->pos_smp = i >= 40 && since < late ? k->pos_smp + moved - (uint32_t)since * 441 / 10 : k->pos_smp + moved; }
        three_draw(&s, mt_song, &desk, 0, &a); for (int n = 0; n < 3; n++) { const struct cdjv_rect r = mt_at(lay, 3, n); int any = 0; for (int q = 0; q < 3; q++) any |= mt_row(&r, 3, q, T_MEM) > 0; red += any && !n; if (lay == CDJV_SINGLE) break; }
    }
    k->loop_active = 0; s.ms = 0; return red;
}
static void meters(void)
{
    static uint16_t was[PX];
    for (int l = 0; l < 4; l += 2) for (int every = 50; every <= 100; every += 50) {
        static const int LOOP[] = { 1, 2, 4, 8, 16, 24, 32, 48, 64, 128 }; int bad = 0; const int lay = MT_LAY[l];
        for (int d = 0; d < 3; d++) for (unsigned i = 0; i < sizeof LOOP / sizeof *LOOP; i++) { const int r = mt_plays(lay, d, every, LOOP[i], 0, 0); if (r) printf("    deck %d, a loop of %d/32 beat: red in %d pictures\n", d + 1, LOOP[i], r); bad += r; }
        CHECK(!bad, "P6 %s, %d ms a picture: a deck in SYNC in a loop of 1/32 to 4 beats, 3/4 and 1 1/2 too, and a MASTER in one: never red", MT_NAME[l], every);
        int jumps = 0, cues = 0, out; for (int d = 1; d < 3; d++) { for (int late = 0; late <= 200; late += 50) { jumps += mt_plays(lay, d, every, 0, 4, late) + mt_plays(lay, d, every, 0, -8, late) + mt_plays(lay, d, every, 0, 1, late); cues += mt_plays(lay, d, every, 0, 0, late); } }
        CHECK(!jumps && !cues, "P7 %s, %d ms a picture: a jump of 1, 4 and 8 beats, and a start whose place comes up to 200 ms late: never red (%d, %d)", MT_NAME[l], every, jumps, cues);
        mt_stage(lay, 3); s.ms = 5000; s.deck[1].pos_smp -= 60000 * 441 / 12600; for (out = 0; out < 20; out++, s.ms += (uint32_t)every) { mt_draw(1); const struct cdjv_rect r = mt_at(lay, 3, 0); if (mt_row(&r, 3, 1, T_MEM)) break; }
        CHECK(out * every >= 250 && out * every <= 300, "P8 %s, %d ms a picture: a tenth of a beat late is red after %d ms", MT_NAME[l], every, out * every);
        s.deck[1].have |= CDJV_LOOP | CDJV_LOOP_BEATS; s.deck[1].loop_active = 1; s.deck[1].loop_beats_x32 = 8; for (int i = 0; i < 9; i++, s.ms += (uint32_t)every) mt_draw(1); { const struct cdjv_rect r = mt_at(lay, 3, 0); out = mt_row(&r, 3, 1, T_MEM); } s.deck[1].loop_active = 0; s.ms = 0;
        CHECK(out > 0, "P9 %s, %d ms a picture: a loop of 1/4 beat that is a tenth of a beat late stays red", MT_NAME[l], every);
    }
    for (int l = 0; l < 4; l++) for (int n = 2; n < 5; n++) {
        const int lay = MT_LAY[l], beat = 60000 * 441 / 1260; struct cdjv_deck *late = &s.deck[1], *hand = n > 2 ? &mt_song[n - 3] : &s.deck[1];
        mt_stage(lay, n); mt_draw(4); int ok = mt_all(lay, n, 0, T_MASTER) && mt_all(lay, n, n - 1, T_TEXT); for (int d = 1; d < n - 1; d++) ok &= mt_all(lay, n, d, T_BEAT); for (int d = 0; d < n; d++) ok &= !mt_all(lay, n, d, T_MEM);
        CHECK(ok, "P1 %s, %d decks: at each deck a row for every deck, in order: the MASTER amber, the one in hand white, the others grey, none red", MT_NAME[l], n);
        late->pos_smp -= (uint32_t)(beat / 10); mt_draw(2); ok = !mt_all(lay, n, 1, T_MEM); mt_draw(2); ok &= mt_all(lay, n, 1, T_MEM) && !mt_all(lay, n, 0, T_MEM) && (n < 3 || !mt_all(lay, n, n - 1, T_MEM));
        s.extra |= CDJV_X_STEP; mt_draw(4); ok &= mt_all(lay, n, 1, T_MEM); s.extra &= (uint8_t)~CDJV_X_STEP; late->pos_smp += (uint32_t)(beat / 10 - beat / 60); mt_draw(4); ok &= !mt_all(lay, n, 1, T_MEM);
        CHECK(ok, "P2 %s, %d decks: a tenth of a beat late is red at every deck, for STEP and SLIDE, and only after three pictures; in time again it is not", MT_NAME[l], n);
        mt_stage(lay, n); hand->playing = 0; mt_draw(4); ok = !mt_all(lay, n, n - 1, T_TEXT) && !mt_all(lay, n, n - 1, T_MEM) && mt_all(lay, n, n - 1, cv_mix(T_BG, T_TEXT, 90)); hand->loaded = 0; mt_draw(4); ok &= !mt_all(lay, n, n - 1, cv_mix(T_BG, T_TEXT, 90)) && mt_all(lay, n, 0, T_MASTER);
        hand->loaded = hand->playing = 1; hand->have &= ~CDJV_GRID; mt_draw(4); ok &= !mt_all(lay, n, n - 1, T_TEXT) && mt_all(lay, n, n - 1, T_PANEL) && mt_all(lay, n, 0, T_MASTER);
        CHECK(ok, "P3 %s, %d decks: a deck that stands is dark; one without a song or without beats has an empty row, and the others stay where they are", MT_NAME[l], n);
        /* nothing lies over the meter: with it off its place holds other things, and with it on every pixel of it is the meter's */
        mt_stage(lay, n); mt_draw(4); int other = 0; for (int i = 0; i < (lay == CDJV_SINGLE ? 1 : n); i++) { const struct cdjv_rect r = mt_at(lay, n, i); other += r.w * r.h - sg_ink(r.x, r.y, r.w, r.h, T_BG) - sg_ink(r.x, r.y, r.w, r.h, T_PANEL) - sg_ink(r.x, r.y, r.w, r.h, T_MASTER) - sg_ink(r.x, r.y, r.w, r.h, T_TEXT) - sg_ink(r.x, r.y, r.w, r.h, T_BEAT); }
        /* it runs: the picture that only changes what is new is the same as one drawn anew; standing, it costs nothing */
        ok = 1; uint32_t still; mt_draw(1); still = a.px_drawn; memcpy(was, a.px, sizeof was);
        for (int i = 0; i < 40; i++) {
            for (int d = 0; d < n; d++) (d < 2 ? &s.deck[d] : &mt_song[d - 2])->pos_smp += 2205; mt_draw(1); memcpy(b.priv, a.priv, sizeof b.priv); s.extra &= (uint8_t)~CDJV_X_METER; three_draw(&s, mt_song, &desk, 0, &b); s.extra |= CDJV_X_METER; three_draw(&s, mt_song, &desk, 0, &b); ok &= !differ(a.px, b.px);
        }
        CHECK(ok && !other && !still && differ(a.px, was), "P4 %s, %d decks: while it runs only what is new is drawn, and it is the same picture; standing it draws %u px, %d px of something else in the meter", MT_NAME[l], n, still, other);
        /* CLASSIC has a large row of beats at each deck in place of the waveforms, in the same colours */
        const int most = lay == CDJV_VERTICAL ? 900 : 2500; const uint16_t dim = cv_mix(T_PANEL, T_MEM, 128); int amber, white, grey, red, late_red;          /* late: not on its beat, so it glows less */
        mt_stage(lay, n); s.extra |= CDJV_X_CLASSIC; desk.d[n - 1].hand = 0; mt_draw(4); white = sg_ink(0, 0, CDJV_W, 435, T_TEXT); amber = sg_ink(0, 0, CDJV_W, 435, T_MASTER); grey = sg_ink(0, 0, CDJV_W, 435, T_BEAT); red = sg_ink(0, 0, CDJV_W, 435, dim);
        desk.d[n - 1].hand = 1; mt_draw(4); white = sg_ink(0, 0, CDJV_W, 435, T_TEXT) - white; ok = amber > most && grey > most * (n - 1) && white > most / 2; late->pos_smp -= (uint32_t)(beat / 10); mt_draw(4); late_red = sg_ink(0, 0, CDJV_W, 435, dim) - red;
        CHECK(ok && late_red > most / 2, "P5 %s, %d decks, CLASSIC: the large beats too: amber %d px, white %d more in the hand, grey %d, red %d more when a deck is late", MT_NAME[l], n, amber, white, grey, late_red);
    }
    desk.decks = 0; desk.d[3] = (struct desk_deck){ 0 };
}
