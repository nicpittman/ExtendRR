/* host_deck3_text.h -- ExtendRR, part of host_deck3_test.c: no text of CDJ View is cut off or lies over another one, with 3 and with 4 decks, in every
 * layout, empty and full ("No song, BROWSE" cut off at the bottom, WIDE over Q).
 *
 * Every text says where it is written (cv_saw in cdjview_gfx.c, only in tests). Its box, from the top of a capital to the line it stands on, has to be
 * its own when the picture is done: nothing filled or written over a part of it, and no part outside of what is drawn. A text that is covered as a
 * whole was replaced, which is no fault.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
extern void (*cv_saw)(const struct cv *v, int x, int y, int w, int h, const char *t);
enum { TX_MOST = 900 };
static struct { int16_t x, y, w, h; int cut; char t[48]; } tx[TX_MOST]; static int tx_n; static int16_t tx_own[PX];
static void tx_saw(const struct cv *v, int x, int y, int w, int h, const char *t)
{
    if (t && (!*t || w <= 0 || tx_n >= TX_MOST - 1)) return;
    const int me = t ? ++tx_n : 0;
    if (t) { tx[me].x = (int16_t)x; tx[me].y = (int16_t)y; tx[me].w = (int16_t)w; tx[me].h = (int16_t)h; tx[me].cut = 0; snprintf(tx[me].t, sizeof tx[me].t, "%s", t); }
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) {
        if (i < v->x0 || i >= v->x1 || j < v->y0 || j >= v->y1) { if (t) tx[me].cut++; continue; }
        tx_own[j * CDJV_W + i] = (int16_t)me;
    }
}
static int tx_bad(const char *what)              /* after a whole picture: how many texts are not whole */
{
    static int left[TX_MOST]; int bad = 0; memset(left, 0, sizeof left);
    for (int i = 0; i < PX; i++) left[tx_own[i]]++;
    for (int i = 1; i <= tx_n; i++) {
        const int all = tx[i].w * tx[i].h, in_lane = strlen(tx[i].t) < 4 && tx[i].h < 14;          /* a cue's letter or a bar's number goes out of the picture with its waveform */
        if (!left[i] || (left[i] * 50 >= all * 49 && !tx[i].cut) || (in_lane && tx[i].cut)) continue;
        bad++; printf("    %s: \"%s\" at %d, %d is not whole: %d of %d%s\n", what, tx[i].t, tx[i].x, tx[i].y, left[i], all, tx[i].cut ? ", outside" : "");
    }
    return bad;
}
/* ---- the decks ---- */
static struct cdjv_deck tx_song[2]; static struct dc_hands tx_st;       /* decks 3 and 4; their fader and knobs */
enum { TX_EMPTY, TX_LOADS, TX_STANDS, TX_FULL, TX_LIES, TX_KINDS };
static void tx_deck(int d, int kind)             /* d 0 .. 3 */
{
    struct cdjv_deck *k = d < 2 ? &s.deck[d] : &tx_song[d - 2]; struct desk_deck *o = &desk.d[d];
    static const char *const T[] = { "Night Circuit With A Long Name", "Parallel Motion And More Of It", "Slow Harbour In The Early Morning", "Glass Garden, The Extended Version" };
    song(k, d == 3 ? 2 : d, T[d]);
    if (kind == TX_EMPTY || kind == TX_LOADS) { memset(k, 0, sizeof *k); k->loading = kind == TX_LOADS; }
    else {
        k->have |= CDJV_ARTIST | CDJV_KEY | CDJV_PITCH; k->artist = "The Lighthouse Keepers"; strcpy(k->key, "10A"); k->bpm_x100 = 17880; k->pitch_x100 = -1088; k->total_ms = 59900; k->elapsed_ms = 8000; k->pos_smp = 352800; k->playing = kind != TX_STANDS;
        if (kind != TX_STANDS) sg_set(k, SG_ALL);
        k->have |= CDJV_RANGE | CDJV_QUANTIZE | CDJV_SYNC; k->range = 100; k->quantize = 1; k->sync = kind != TX_STANDS; k->master_tempo = 1; if (kind == TX_FULL) { k->loop_active = 1; k->loop_beats_x32 = 1; k->have |= CDJV_LOOP | CDJV_LOOP_BEATS; }
    }
    if (d < 2) { board_real(o, d, k, 256, 1); o->master = (uint8_t)(!d && kind == TX_FULL); }
    else {
        k->third = (uint8_t)(d - 1); fresh(); bt.k = k; in.decks = (uint8_t)desk.decks; in.one = 1; bt.can = 1; tx_st.on = LH_ALL; for (int i = 0; i < LH_N; i++) tx_st.c[i].val = i == LH_FADER ? 1.f : .5f; bt.st = &tx_st; bt.load = 500; bt.picks = -1; h.side = 0; in.xf = DC_XF_OPEN; in.pct = 100;
        in.x = kind == TX_EMPTY ? DC_X_NONE : kind == TX_LOADS ? DC_X_LOADS : kind == TX_STANDS ? DC_X_STANDS : DC_X_PLAYS; state(); *o = d3; o->n = (uint8_t)(d + 1); o->mine = 1;
    }
    if (kind == TX_LIES) { o->heard = 100; o->lies = 1; o->rest = 1; o->state = DS_AIR; }
    if (kind == TX_STANDS) o->state = d & 1 ? DS_CUED : DS_READY;
    if (kind == TX_FULL && d > 1) { o->state = DS_SOON; o->soon = 12; }
}
static void file_badges(void)
{
    static const char *const NAME[] = { "STACKED", "DOUBLE", "SINGLE", "VERTICAL" }; static const uint8_t LAY[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_SINGLE, CDJV_VERTICAL };
    static uint16_t off[PX], other[PX], unknown[PX], flac[PX];
    CHECK(cdjv_file_chip(NULL, 300, 0, 18, 1) == 300 - cdjv_file_chip_w(1, 0) - 5, "F5 null-context measurement reserves one badge and never draws");
    for (int l = 0; l < 4; l++) for (int n = 3; n <= 4; n++) for (int big = 0; big < (LAY[l] == CDJV_SINGLE ? n : 1); big++) {
        stage(); s.layout = LAY[l]; desk.decks = (uint8_t)n; desk.left = 3; desk.right = n > 3 ? 4 : 2;
        for (int d = 0; d < n; d++) tx_deck(d, TX_FULL);
        board_rest(&desk); t_file = 0; memset(a.priv, 0, sizeof a.priv); three_draw(&s, tx_song, &desk, big, &a); memcpy(off, a.px, sizeof off);
        for (int d = 0; d < n; d++) { struct cdjv_deck *k = d < 2 ? &s.deck[d] : &tx_song[d - 2]; k->file_type = RRP_FILE_OTHER; }
        memset(a.priv, 0, sizeof a.priv); three_draw(&s, tx_song, &desk, big, &a); memcpy(other, a.px, sizeof other);
        for (int d = 0; d < n; d++) { struct cdjv_deck *k = d < 2 ? &s.deck[d] : &tx_song[d - 2]; k->file_type = RRP_FILE_UNKNOWN; }
        memset(a.priv, 0, sizeof a.priv); three_draw(&s, tx_song, &desk, big, &a); memcpy(unknown, a.px, sizeof unknown);
        t_file = 1; s.extra16 = CDJV_X_FILE; for (int d = 0; d < n; d++) { struct cdjv_deck *k = d < 2 ? &s.deck[d] : &tx_song[d - 2]; k->file_type = RRP_FILE_FLAC; k->have |= CDJV_FLAC; if (d > 1) { struct desk_deck *o = &desk.d[d]; o->flac = 1; } }
        memset(a.priv, 0, sizeof a.priv); tx_n = 0; memset(tx_own, 0, sizeof tx_own); cv_saw = tx_saw; three_draw(&s, tx_song, &desk, big, &a); cv_saw = NULL; memcpy(flac, a.px, sizeof flac);
        int badges = 0, outside = tx_bad(NAME[l]);
        int pixel_change = differ(off, flac);
        for (int i = 1; i <= tx_n; i++) if (!strcmp(tx[i].t, "[FLAC]") || !strcmp(tx[i].t, "[F]")) badges++;
        CHECK(!memcmp(off, other, sizeof off) && !memcmp(off, unknown, sizeof off), "F5 %s, %d decks, deck %d: OFF, other and unknown are byte-identical", NAME[l], n, big + 1);
        CHECK(pixel_change > 20 && badges == n && !outside, "F5 %s, %d decks, deck %d: one [FLAC] per deck, no duplicate or cut text (%d badges, %d pixels changed)", NAME[l], n, big + 1, badges, pixel_change);
    }
    t_file = 0;
}

/* TIME MODE of a deck's side: the time that is left with a minus, or how long it has played; the last 30 seconds are those of the song */
static void time_mode(void)
{
    static const char *const NAME[] = { "STACKED", "DOUBLE", "SINGLE", "VERTICAL" }; static const uint8_t LAY[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_SINGLE, CDJV_VERTICAL };
    static uint16_t left[PX]; struct desk_deck o; memset(&o, 0, sizeof o);
    stage(); struct cdjv_deck *k = &s.deck[0]; k->total_ms = 60000; k->elapsed_ms = 12300;
    board_clock(&o, k, 0); CHECK(!strcmp(o.time, "00:47") && o.left && !o.last, "TM1 what is left: %s", o.time);
    board_clock(&o, k, 1); CHECK(!strcmp(o.time, "00:12") && !o.left && !o.last, "TM1 how long it has played: %s, without the minus, and 12 seconds in are not its last ones", o.time);
    k->elapsed_ms = 41000; board_clock(&o, k, 1); CHECK(!strcmp(o.time, "00:41") && o.last, "TM1 19 seconds before its end it is in its last ones, whichever time is shown: %s", o.time);
    for (int l = 0; l < 4; l++) for (int n = 3; n <= 4; n++) {
        stage(); s.layout = LAY[l]; desk.decks = (uint8_t)n; desk.left = 3; desk.right = n > 3 ? 4 : 2; for (int d = 0; d < n; d++) { tx_deck(d, TX_STANDS); desk.d[d].left = 1; }
        board_rest(&desk); memset(a.priv, 0, sizeof a.priv); three_draw(&s, tx_song, &desk, 0, &a); memcpy(left, a.px, sizeof left);
        for (int d = 0; d < n; d++) desk.d[d].left = 0;
        memset(a.priv, 0, sizeof a.priv); three_draw(&s, tx_song, &desk, 0, &a); const int px = differ(left, a.px);
        CHECK(px >= 10 * n && px <= 24 * n, "TM2 %s, %d decks: only the minus comes and goes, no digit moves (%d px)", NAME[l], n, px);
    }
}
/* four decks, SINGLE: the three low rows. The waveform has the height of its row, not what a line for the next cue leaves of it */
static void low_lanes(void)
{
    stage(); s.layout = CDJV_SINGLE; desk.decks = 4; desk.left = 3; desk.right = 4; for (int d = 0; d < 4; d++) tx_deck(d, TX_STANDS);
    memset(band, 100, sizeof band); board_rest(&desk); memset(a.priv, 0, sizeof a.priv); three_draw(&s, tx_song, &desk, 0, &a);
    int low = 99, rows = 0, at = 0;              /* the loud song is one block: how high it is in every row but the large one, in a column without a sign */
    for (int y = 0; y < CDJV_H; y++) {
        int lit = 0; for (int x = 500; x < 540; x++) lit += a.px[y * CDJV_W + x] != T_BG && a.px[y * CDJV_W + x] != 0;
        if (lit > 36) { at++; continue; }
        if (at > 8) { rows++; if (at < low) low = at; }
        at = 0;
    }
    CHECK(rows >= 4 && low >= 20, "LL1 the lowest of %d waveforms is %d px high", rows, low);
}
static void texts(void)
{
    static const char *const NAME[] = { "STACKED", "DOUBLE", "SINGLE", "VERTICAL" }; static const uint8_t LAY[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_SINGLE, CDJV_VERTICAL };
    static const char *const KIND[] = { "empty", "loading", "stopped", "all signs", "TAKE IT" };
    for (int l = 0; l < 4; l++) for (int n = 3; n <= 4; n++) for (int classic = 0; classic < 2; classic++) {
        int bad = 0, pictures = 0, words_ = 0;
        for (int kind = 0; kind <= TX_KINDS; kind++) for (int meter = 0; meter < 2; meter++) for (int big = 0; big < (LAY[l] == CDJV_SINGLE ? n : 1); big++) {
            char what[80]; snprintf(what, sizeof what, "%s, %d decks, %s%s%s, deck %d", NAME[l], n, kind < TX_KINDS ? KIND[kind] : "one of each", classic ? ", classic" : "", meter ? ", meter" : "", big + 1);
            stage(); s.layout = LAY[l]; s.extra = (uint8_t)((classic ? CDJV_X_CLASSIC : 0) | (meter ? CDJV_X_METER : 0)); desk.decks = (uint8_t)n; desk.left = 3; desk.right = n > 3 ? 4 : 2;
            for (int d = 0; d < n; d++) tx_deck(d, kind < TX_KINDS ? kind : (d + 1) % TX_KINDS);
            desk.d[2].hand = 1; desk.next[0] = 0; board_rest(&desk);
            memset(a.priv, 0, sizeof a.priv); tx_n = 0; memset(tx_own, 0, sizeof tx_own); cv_saw = tx_saw; three_draw(&s, tx_song, &desk, big, &a); cv_saw = NULL;
            bad += tx_bad(what); pictures++; words_ += tx_n;
        }
        CHECK(!bad && words_ > 20 * pictures, "T1 %s, %d decks%s: %d pictures, %d texts, none cut off or under another", NAME[l], n, classic ? ", classic look" : "", pictures, words_);
    }
}
