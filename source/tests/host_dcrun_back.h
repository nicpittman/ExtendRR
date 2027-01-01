/* host_dcrun_back.h -- ExtendRR: deck 3's song is there again after one was in the player's own screens, or all mods were off (dc_back.c), for
 * tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static struct xd_info now3(void) { struct xd_info i = { 0 }; xd_get(0, &i); return i; }
static int plays3(void) { E_IN; int n = X.plays; E_OUT; return n; }
/* a song on deck 3, at 40 s, which is its cue point; and hot cue D set there by hand */
static int32_t song_at_40(void)
{
    song_on_3(); for (int i = 0; i < 200 && dc_song_reading(0); i++) usleep(10000);
    polls(60); xd_seek(0, 40 * XD_RATE); polls(60); key(RRP_KEY_CUE, 0); polls(60);
    key(RRP_KEY_PAD1 + 3, 0); polls(60);          /* the pads are hot cues A to D already: HOT CUE once more would be E to H */
    return now3().pos;
}
static int hot_d(void) { pthread_mutex_lock(&dc_about_m); int at = dc_about[0].cues[3].set ? dc_about[0].cues[3].at : -1; pthread_mutex_unlock(&dc_about_m); return at; }
/* deck 3 goes away by *what = a, and comes back by = z */
#define AWAY(what, a, z) do { what = a; for (int n_ = 0; n_ < 200 && (dk_state != DOWN || X.on); n_++) polls(20); polls(200); what = z; UNTIL(dk_state == UP); } while (0)
static void all_off_and_on(void) { AWAY(t_mods, 0, 1); }
static int there(int32_t at, int32_t by) { return UNTIL(now3().state == XD_READY && now3().id == 11 && now3().pos >= at - by && now3().pos <= at + by); }

static void comes_back(void)
{
    char t[200]; uint8_t b[32] = { 0 };
    set("off"); is_down(6000); t_view = t_list = t_vj = 0; set("mix"); set_fader("fader 1"); cross(500); polls(900);
    int32_t at = song_at_40(), c0 = hot_d(); snprintf(t, sizeof t, "B0 a song on deck 3, at 40 s, with a cue point and a hot cue there (%d ms, %d ms, %d ms)", (int)(at / 44.1), (int)(LK(D3.cue) / 44.1), (int)(c0 / 44.1));
    CHECK(at > 39 * XD_RATE && at < 41 * XD_RATE && LK(D3.cue) == at && c0 > 39 * XD_RATE && c0 < 41 * XD_RATE, t);
    /* the player's own screens: nothing of it is touched */
    key(RRP_KEY_PLAY, 0); polls(200); int n = loads(), p = plays3(), cyc = X.cycles;
    #define ON(i) ((i).state == XD_PLAYING && (i).id == 11 && loads() == n && plays3() == p && X.cycles == cyc)
    t_view = 1; polls(200); t_view = 0; polls(400); t_view = 1; polls(200); CHECK(ON(now3()), "B1 our view, the player's own screen for a while, our view again: it plays on");
    t_view = 0; t_list = 1; polls(400); t_list = 0; t_view = 1; polls(200); CHECK(ON(now3()), "B1 BROWSE and the player's list: it plays on");
    t_ours = 1; polls(400); t_ours = 0; polls(100); CHECK(ON(now3()), "B1 our song list: it plays on");
    t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); key(RRP_KEY_BACK, -1); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b); polls(100); t_view = 0; polls(300); t_view = 1; polls(100); CHECK(ON(now3()), "B1 SHIFT + BACK, and back: it plays on");
    key(RRP_KEY_VINYL, 0); polls(60); if (LK(D3.h.side) != DC_SIDE) { key(RRP_KEY_VINYL, 0); polls(60); } key(RRP_KEY_CUE, 0); polls(100); CHECK(now3().state == XD_READY && now3().pos == at, "B1 CUE: it stands at its cue point");
    /* all mods off for some seconds, both SHIFT held */
    n = loads(); p = plays3(); AWAY(t_mods, 0, 1);
    snprintf(t, sizeof t, "B2 all mods off and on while it stands: the same song, where it stood (at %d ms, %d loads)", (int)(now3().pos / 44.1), loads() - n); CHECK(there(at, 0), t);
    CHECK(loads() == n + 1 && plays3() == p && LK(D3.h.side) < 0 && faded() == 0 && LK(D3.cue) == at, "B2 it stands, silent; its cue point is where it was, and the hands are on deck 1");
    for (int i = 0; i < 200 && dc_song_reading(0); i++) usleep(10000);
    CHECK(hot_d() == c0 && beats_here() == 400, "B2 with its beats, and the hot cue that a hand had set");
    /* while it plays */
    key(RRP_KEY_VINYL, 0); polls(60); key(RRP_KEY_PLAY, 0); polls(1200); p = plays3(); int32_t was = now3().pos; AWAY(t_mods, 0, 1);
    snprintf(t, sizeof t, "B3 while it plays: it comes back and stands where it was (%d ms after %d)", (int)(now3().pos / 44.1), (int)(was / 44.1)); CHECK(was > at + XD_RATE / 2 && there(was + XD_RATE / 8, XD_RATE / 4), t); CHECK(plays3() == p, "B3 and it never starts by itself");
    /* its headphones CUE stays off, a hot cue that was deleted stays deleted */
    key(RRP_KEY_VINYL, 0); polls(60); t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, b); key(RRP_KEY_MASTERTEMPO, 0); key(RRP_KEY_PAD1 + 3, 0); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, b); polls(100);
    int cue = LK(D3.phones), hot = hot_d(); AWAY(t_mods, 0, 1); was = LK(D3.cue); there(now3().pos, 0); for (int i = 0; i < 200 && dc_song_reading(0); i++) usleep(10000); polls(60);
    CHECK(!cue && hot == -1 && now3().id == 11 && !LK(D3.phones) && hot_d() == -1, "B4 its headphones CUE was off, and a hot cue was deleted: both stay so");
    /* its fader, its knobs and its loop */
    set_fader("fader"); desk_1(); key(RRP_KEY_VINYL, 0); polls(60); moves(HOLD_FADER, 0.f); moves(HOLD_FADER, .6f); moves(HOLD_LOW, .3f); key(RRP_KEY_PLAY, 0); polls(900); key(RRP_KEY_BEATLOOP, 0); key(RRP_KEY_PAD1 + 1, 0); int runs = UNTIL(LK((int)D3.in.loop) == 2); int32_t la = 0, lb = 0, ra = 0, rb = 0; dc_lock(0); dc_hop_loop(&la, &lb); dc_unlock();
    AWAY(t_mods, 0, 1); int back_ = UNTIL(now3().state == XD_READY && LK((int)D3.in.loop) == 1 && !dc_back_waits()); polls(100); dc_lock(0); dc_hop_loop(&ra, &rb); float f3 = D3.st.c[LH_FADER].val, l3 = D3.st.c[LH_LOW].val; dc_unlock();
    snprintf(t, sizeof t, "B9 with a loop that ran, its fader at 60 %% and its bass low: the same afterwards, RELOOP takes the loop, and it stands (fader %d, LOW %d, loop %d to %d)", (int)(f3 * 100 + .5f), (int)(l3 * 100 + .5f), (int)ra, (int)rb); CHECK(runs && back_ && lb > la && ra == la && rb == lb && near(f3, .6f) && near(l3, .3f), t);
    moves(HOLD_LOW, .5f); moves(HOLD_FADER, 1.f); set_fader("fader 1");
    /* twice, before the song is there again */
    at = now3().pos; t_mods = 0; for (int i = 0; i < 200 && (dk_state != DOWN || X.on); i++) polls(20); t_mods = 1; UNTIL(dk_state == UP); polls(30); AWAY(t_mods, 0, 1); CHECK(there(at, 0), "B5 off again before it was there: it comes back all the same");
    /* the other ways of the same kind */
    AWAY(t_computer, 1, 0); CHECK(there(at, 0), "B6 a computer has the player for a while: the song comes back, too");
    strcpy(t_load, "on"); for (int i = 0; i < 200 && (dk_state != DOWN || X.on); i++) polls(20); strcpy(t_load, "off"); UNTIL(dk_state == UP); CHECK(there(at, 0), "B6 the load test: so does it");
    /* while it waits the screen says that it loads, and another song may come */
    t_mods = 0; for (int i = 0; i < 200 && (dk_state != DOWN || X.on); i++) polls(20); t_mods = 1; UNTIL(dk_state == UP);
    static struct dc_seen e; int seen = 0, empty = 0, said = 0;
    for (int i = 0; i < 100; i++) { polls(5); if (!dc_seen_get(&e) || !e.is) continue; seen++; empty += strcmp(e.desk.d[2].title, "First") != 0; said += e.desk.d[2].state == DS_LOADS && e.k.loading && !e.k.loaded; }
    snprintf(t, sizeof t, "B7 the first picture has its title and says LOADING, it is never an empty deck (%d pictures, %d empty, %d LOADING)", seen, empty, said); CHECK(seen && !empty && said, t); there(at, 0);
    /* what is meant to be gone is gone */
    uint8_t c[32] = { 0 }; t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, c); t_key(RRP_KEY_LOAD, 1, RRP_OP_DOWN, c); UNTIL(now3().state == XD_EMPTY); t_key(RRP_KEY_LOAD, 1, RRP_OP_UP, c); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, c); t_to = NULL; polls(60);
    AWAY(t_mods, 0, 1); polls(600); CHECK(now3().state == XD_EMPTY, "B8 its song was taken off with SHIFT + LOAD held: nothing comes back");
    song_on_3(); polls(60); t_mods = 0; for (int i = 0; i < 200 && (dk_state != DOWN || X.on); i++) polls(20); set("off"); polls(60); t_mods = 1; polls(60); set("mix"); UNTIL(dk_state == UP); polls(700); CHECK(now3().state == XD_EMPTY, "B8 deck 3 was switched off itself: it begins empty");
    set("off"); is_down(6000);
}
