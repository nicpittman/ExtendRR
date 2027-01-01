/* host_deck3_smooth.h -- ExtendRR, part of host_deck3_test.c: Smooth waveform with two, three and four decks (dc_three.c; the lane itself has its tests in cdjview_smooth.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static struct cdjv_deck *sw_deck(int d) { return d < 2 ? &s.deck[d] : &mt_song[d - 2]; }
static void sw_at(int n, double smp, int fine) { for (int d = 0; d < n; d++) { struct cdjv_deck *k = sw_deck(d); const double at = smp + d * (4 * 60000 * 44.1 / 126); k->pos_smp = (uint32_t)at; k->pos_fine = at; k->smooth = (uint8_t)(fine >> d & 1); } }
static void smooth4(void)
{
    static uint16_t scr[PX], stock[PX]; static struct cdjv_canvas anew; static const uint8_t WAY[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_SINGLE, CDJV_VERTICAL, CDJV_DJ }; static const char *const SAY[] = { "STACKED", "DOUBLE", "SINGLE", "VERTICAL", "under VJ View" };
    for (int l = 0; l < 5; l++) for (int n = 2; n <= 4; n++) {
        int bad = 0, copied = 0, own = 1, still = 1, much = 0; uint32_t most = 0;
        mt_stage(WAY[l], n); s.extra |= CDJV_X_SECTIONS; sw_at(n, 300000, 15);
        for (int f = 0; f < 60; f++) {
            sw_at(n, f == 40 ? 900000 : 300000 + f * 2205.37, f > 50 ? f & 15 : 15); three_draw(&s, mt_song, &desk, 0, &a); if (f && f != 40 && f != 41 && f < 50 && a.px_new > most)          /* 40: a jump there, 41: and back */
                 most = a.px_new;
            for (unsigned r = 0; r < a.nrects; r++) for (int y = a.rect[r].y; y < a.rect[r].y + a.rect[r].h; y++) memcpy(scr + y * CDJV_W + a.rect[r].x, a.px + y * CDJV_W + a.rect[r].x, (size_t)a.rect[r].w * 2);
            memcpy(anew.px, a.px, sizeof anew.px); memset(anew.priv, 0, sizeof anew.priv); three_draw(&s, mt_song, &desk, 0, &anew); bad += differ(a.px, anew.px) != 0; copied += differ(a.px, scr) != 0;
        }
        /* each deck for itself: with it on deck d alone, only that deck's picture is another one */
        sw_at(n, 500123, 0); memset(a.priv, 0, sizeof a.priv); three_draw(&s, mt_song, &desk, 0, &a); memcpy(stock, a.px, sizeof stock); int none = 0;
        for (int d = 0; d < n; d++) { sw_at(n, 500123, 1 << d); three_draw(&s, mt_song, &desk, 0, &a); const int px = differ(a.px, stock); if (!px) none++; else much++; }
        own = !none && much == n;
        for (int d = 0; d < n; d++) sw_deck(d)->playing = 0;
        sw_at(n, 500123, 0); memset(a.priv, 0, sizeof a.priv); three_draw(&s, mt_song, &desk, 0, &a); memcpy(stock, a.px, sizeof stock); sw_at(n, 500123, 15); memset(a.priv, 0, sizeof a.priv); three_draw(&s, mt_song, &desk, 0, &a); still = !differ(a.px, stock);
        CHECK(!bad && !copied, "SW1 %s, %d decks: 60 pictures by parts of a column, a jump, decks with it beside decks without: as drawn anew (%d are not), all of it is copied to the screen (%d are not)", SAY[l], n, bad, copied);
        CHECK(own && still, "SW2 %s, %d decks: it is there on every deck, SINGLE's small ones too (%d), and one that stands is drawn as without it", SAY[l], n, much);
        CHECK(most < 3000, "SW3 %s, %d decks: no waveform is painted anew for it: at most %u new points in a picture", SAY[l], n, most);
    }
}
