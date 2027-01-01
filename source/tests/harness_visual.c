/* harness_visual.c -- ExtendRR bench: harness modes `visual`, `visual_refused`, `visual_hands`, `visual_old` and `visual_line` (the visualiser, src/mods/visual).
 * Included by harness.c after harness_cdjview.c, whose player, decks and fake plane it uses. What the pictures look
 * like is tests/visual_test.c's job; here they have to appear, move, change places with CDJ View and make way.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
/* VJ View with that picture; vis = off: what CDJ View has, or off */
static void vz_cfg(const char *vis, const char *view) { char t[80]; snprintf(t, sizeof t, "view = vj view\nvj_picture = %s\n", vis); cv_cfg(view, strcmp(vis, "off") ? t : ""); }
static int vz_all(const uint16_t *a, const uint16_t *b) { return cv_differ(a, b, 0, 0, 800, 480, 1); }

/* the DJ's hands: SHIFT + BROWSE, the pads, the strip of both tracks */
static void vz_pad(int deck, int n, unsigned op) { mk_key(0x4116u + (unsigned)n, (unsigned)deck, op, 0); }
static int vz_uneven(const uint16_t *p)    /* points unlike the one across the middle, by more than the scaling does */
{
    int n = 0;
    for (int y = 60; y < 400; y++) for (int x = 0; x < 400; x += 3) {
        int l = p[y * 800 + x], r = p[y * 800 + 799 - x];
        n += abs((l >> 11) - (r >> 11)) > 3 || abs((l >> 5 & 63) - (r >> 5 & 63)) > 6 || abs((l & 31) - (r & 31)) > 3;
    }
    return n;
}
static void cv_shift_back(int hold)
{
    mk_key(0x4103, 1, 0, 0); mk_key(0x4207, 0, 0, 0); if (hold) mk_key(0x4207, 0, 1, 0);
    mk_key(0x4207, 0, 2, 0); mk_key(0x4103, 1, 2, 0);
}
static void bs_hold(int ms);               /* harness_both.c: both SHIFT keys */
static void vz_screen(int d)               /* SHIFT held + turn to the end: the box with the screens */
{
    mk_key(0x4103, 1, 0, 0); cv_play(250); for (int i = 0; i < 4; i++) { mk_key(0x4206, 1, 4, d); cv_play(60); } mk_key(0x4103, 1, 2, 0); cv_play(1500);
}
static int visual_hands(void)
{
    static uint16_t a[CV_N], b[CV_N]; int n0;
    fails = 0;
    cv_setup(); cv_mixer(1);
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    vz_cfg("terrain", "double");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    CV(cv_up() && CV_LOG("CDJVIEW_SHOWN visualiser"), "VH1 VJ View is up");
    cv_snap(a); cv_play(200); cv_snap(b);
    CV(cv_differ(a, b, 0, 414, 800, 66, 1) > 3000, "VH2 both waveforms run along the bottom");
    n0 = g_onkey_calls; cv_shift_browse();
    CV(cv_boot() && cv_says("view", "player") && g_onkey_calls == n0 + 2, "VH3 SHIFT + BROWSE: the player's own screen; the player hears only SHIFT");
    cv_shift_browse(); CV(cv_up() && cv_says("view", "vj view") && !CV_LOG("CDJVIEW_SHOWN double"), "VH4 again: VJ View");
    { const uint16_t ink = 0xfc83; int no = 0, one = 0, two = 0, word = 0, time = 0;            /* T_LOOP */
      cv_snap(a); for (int i = 414 * 800; i < CV_N; i++) no += a[i] == ink;
      uint8_t *p = (uint8_t *)cv_stat[0]; p[47] = 1; p[36] = 4; p[38] = 1; cv_stat[0][60 / 4] = 1000; cv_stat[0][64 / 4] = 200000; jf_loop = 1; cv_play(700); cv_snap(b);
      for (int i = 414 * 800; i < CV_N; i++) if (b[i] == ink) { if (i < 447 * 800) one++; else two++; }
      printf("INFO VH4b %d orange in deck 1's row, %d in deck 2's\n", one, two); CV(!no && one > 800 && !two, "VH4b a loop on deck 1: orange in its waveform along the bottom, with its length, and only there");
      p[47] = 0; cv_stat[0][60 / 4] = cv_stat[0][64 / 4] = 0; jf_loop = 0; cv_load(1, 7, 303); cv_play(700); cv_snap(b);
      for (int y = 450; y < 478; y++) for (int x = 244; x < 390; x++) word += b[y * 800 + x] == 0xffff;
      for (int y = 450; y < 478; y++) for (int x = 620; x < 706; x++) time += b[y * 800 + x] == 0;
      printf("INFO VH4c %d white in the word, %d black where the time stands\n", word, time); CV(word > 200 && time > 86 * 28 - 60, "VH4c deck 2 loads: LOADING in its row, no time left of the song before"); cv_load(1, 18, 303); cv_play(1500); }
    vz_cfg("off", "double"); cv_play(900); { int cdj = CV_LOG("CDJVIEW_SHOWN double"); cv_shift_browse(); int down = cv_boot(); cv_shift_browse();
      CV(cdj && down && cv_up() && cv_says("view", "cdj view"), "VH5 CDJ View chosen: now it is the player's screen and CDJ View, VJ View never comes in between"); }
    vz_cfg("terrain", "double"); cv_play(900);
    n0 = g_onkey_calls; mk_key(0x4207, 0, 0, 0); mk_key(0x4207, 0, 2, 0); cv_play(500);
    CV(cv_up() && g_onkey_calls == n0, "VH5b BACK alone does not open the player's list behind them, the pictures stay");
    n0 = g_onkey_calls; cv_shift_back(0); cv_play(700);
    CV(cv_boot() && g_onkey_calls == n0 + 4 && CV_LOG("CDJVIEW_KEY SHIFT . BACK: the player.s own screen") && cv_says("view", "player"), "VH5c SHIFT + BACK leaves it: the menu says so");
    cv_shift_browse(); cv_play(300); CV(cv_up() && cv_says("view", "vj view") && !system("grep VISUALISER /dev/shm/extendrr/extendrr.log | tail -1 | grep -q terrain"), "VH5d SHIFT + BROWSE: the last view again, with its picture");
    cv_shift_back(1); cv_play(900); CV(cv_boot() && !CV_LOG("MENU_OPEN"), "VH5e SHIFT + BACK held: leaves it just the same, and no MODS menu"); cv_shift_browse(); cv_play(400);
    /* knob, menu and views together */
    vz_cfg("off", "double"); cv_play(900); { int cdj = cv_up() && !system("grep CDJVIEW_SET /dev/shm/extendrr/extendrr.log | tail -1 | grep -q double"); n0 = g_onkey_calls; mk_key(0x4206, 1, 4, 1); cv_play(600);
      CV(cdj && g_onkey_calls == n0 && CV_LOG("SETTING cdjview_zoom = 2 bars"), "VH5f CDJ View chosen: it comes to the front, and the knob is its zoom"); }
    cv_shift_back(0); cv_play(700); { int gone = cv_boot(); cv_shift_browse(); cv_play(300); mk_key(0x4206, 1, 4, -1); cv_play(600); CV(gone && cv_up() && !system("test $(grep -c 'SETTING cdjview_zoom = 4 bars' /dev/shm/extendrr/extendrr.log) -ge 1"), "VH5g left from CDJ View: CDJ View is what comes back, the knob is its zoom again"); }
    vz_cfg("ring", "double"); cv_play(300); for (int i = 0; i < 20 && !cv_up(); i++) cv_play(100);      /* on a busy computer it comes later; SHIFT + BACK is for a view that is up */
    cv_shift_back(0); cv_shift_browse(); cv_play(700); CV(cv_up(), "VH5h away and back at once: nothing is lost");
    /* what the player has to say: an error of a deck on a red band, anything over the whole screen on the player's own */
    vz_cfg("terrain", "off"); { int red = 0, still = 0; cv_play(7500);
      W32(CV_MSG_DECK(1)) = 102; cv_play(400); cv_snap(a); for (int i = 0; i < 40 * 800; i++) red += a[i] == 0xa000;
      W32(CV_MSG_DECK(1)) = 119; cv_play(400); cv_snap(b); for (int i = 0; i < 40 * 800; i++) still += b[i] == 0xa000;
      CV(cv_up() && red > 20000 && still < 100, "VH5i deck 2: E-8302 is said on a red band; SYNC ON is not an error");
      W32(CV_MSG_DECK(1)) = 199; cv_play(300); int unknown = cv_boot(); W32(CV_MSG_DECK(1)) = 0; cv_play(500);
      W32(CV_MSG_STATUS) = 201; cv_play(160); int gone = cv_boot(); W32(CV_MSG_STATUS) = 0; cv_play(500);
      CV(unknown && gone && cv_up(), "VH5j a USB error, or a text without words here: the player's own screen, and the pictures are back after it"); }
    { cv_menu(); cv_play(400); W32(CV_MSG_BROWSE) = 314; for (int i = 0; i < 20 && !(CV_LOG("MENU_WARNING the player shows message 314") && cv_boot()); i++) cv_play(100); int notice = CV_LOG("MENU_WARNING the player shows message 314") && cv_boot(); W32(CV_MSG_BROWSE) = 0; cv_play(900);      /* the menu is back by itself (menu/aside.c) */
      W32(CV_MSG_STATUS) = 201; cv_play(400); int error = CV_LOG("MENU_WARNING the player shows message 201") && cv_boot(); W32(CV_MSG_STATUS) = 0; cv_play(900); cv_menu(); cv_play(500);
      CV(notice && error && cv_up(), "VH5k the MODS menu is open, warnings not set: a notice (a box under the menu) takes it away, and so does an error; it comes back each time"); }
    /* pads: the picture has the hot cue pads of a deck that plays, and SHIFT + any pad */
    { static uint32_t objs[2]; uint32_t *ui = (uint32_t *)(uintptr_t)W32(0x187266c); sc_objects(); for (int d = 0; d < 2; d++) objs[d] = (uint32_t)(uintptr_t)sc_pl[d]; ui[0x3c / 4] = (uint32_t)(uintptr_t)objs; ui[0x44 / 4] = 5; }
    SC_MODE(0) = SC_MODE(1) = 0; cv_play(300);
    n0 = g_onkey_calls; for (int i = 1; i <= 4; i++) { vz_pad(1, i, 0); vz_pad(1, i, 2); }
    CV(g_onkey_calls == n0, "VH6 vj_pads not set: the hot cue pads of a deck that plays are the picture's");
    { int ok = 1; for (int m = 2; m <= 4; m++) { SC_MODE(0) = m; n0 = g_onkey_calls; vz_pad(1, 2, 0); vz_pad(1, 2, 2); ok &= g_onkey_calls == n0 + 2; } SC_MODE(0) = 0; CV(ok, "VH6b loop, slip loop and beat jump pads: the player's"); }
    { int p2 = jf_play2, s2 = (int)cv_stat[1][1]; jf_play2 = 0; cv_stat[1][1] = 4; cv_play(700);
      n0 = g_onkey_calls; vz_pad(2, 1, 0); vz_pad(2, 1, 2); int still = g_onkey_calls - n0; vz_pad(1, 1, 0); vz_pad(1, 1, 2);
      CV(still == 2 && g_onkey_calls == n0 + 2, "VH6c deck 2 stands still: its hot cues are the player's, deck 1's are not"); jf_play2 = p2; cv_stat[1][1] = (uint32_t)s2; cv_play(500); }
    { static const char *const NAME[] = { "aurora", "lasers", "pulsar", "kaleido", "tunnel", "terrain", "swarm", "ring" }; int ok = 1; char want[80]; n0 = g_onkey_calls;
      for (int k = 0; k < 8; k++) { mk_key(0x4103, 2, 0, 0); vz_pad(1 + k / 4, 1 + k % 4, 0); vz_pad(1 + k / 4, 1 + k % 4, 2); mk_key(0x4103, 2, 2, 0); cv_play(500); snprintf(want, sizeof want, "grep 'VISUALISER [a-z]*$' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q %s", NAME[k]); ok &= !system(want); }
      CV(ok && g_onkey_calls == n0 + 16, "VH6d SHIFT + pad 1 to 4 of deck 1, then of deck 2: the eight pictures, and no pad reaches the player"); }
    /* a favourite: SHIFT + pad 2 of deck 2 held while VORTEX shows; then a file that has them by name */
    cv_cfg("off", "view = vj view\nvj_picture = vortex\n"); cv_play(900); n0 = g_onkey_calls; mk_key(0x4103, 2, 0, 0); vz_pad(2, 2, 0); cv_play(300); int peek = cv_says("vj_picture", "terrain"); cv_play(1000); vz_pad(2, 2, 2);
    CV(peek && cv_says("vj_picture", "vortex") && cv_says("vj_favorites", "1,2,3,4,5,10,7,8"), "VH6f held for a second: its picture shows, then the one from before is back, and on that pad");
    vz_pad(1, 3, 0); vz_pad(1, 3, 2); cv_play(900); int other = cv_says("vj_picture", "pulsar"); vz_pad(2, 2, 0); vz_pad(2, 2, 2); mk_key(0x4103, 2, 2, 0); cv_play(900); CV(other && cv_says("vj_picture", "vortex") && g_onkey_calls == n0 + 2, "VH6g a short press picks it from then on");
    cv_cfg("off", "view = vj view\nvj_favorites = vortex, wormhole, prism, ripple, nebula, hyper, hive, crystal\n"); cv_play(900); mk_key(0x4103, 2, 0, 0); vz_pad(2, 1, 0); vz_pad(2, 1, 2); mk_key(0x4103, 2, 2, 0); cv_play(900);
    CV(cv_says("vj_picture", "nebula"), "VH6i vj_favorites with eight names: pad 1 of deck 2 is the fifth");
    cv_cfg("off", "view = vj view\nvj_picture = skyline\n"); cv_play(900); CV(cv_says("vj_picture", "pulsar") && CV_LOG("VISUALISER pulsar"), "VH6h vj_picture = skyline in an older file: PULSAR, which took its place");
    cv_cfg("off", "view = vj view\nvj_picture = terrain\nvj_pads = off\n"); cv_play(900); n0 = g_onkey_calls; vz_pad(1, 1, 0); vz_pad(1, 1, 2); mk_key(0x4103, 1, 0, 0); vz_pad(1, 1, 0); vz_pad(1, 1, 2); mk_key(0x4103, 1, 2, 0);
    CV(g_onkey_calls == n0 + 6 && CV_LOG("VISUALISER pads: off"), "VH6e vj_pads = off: all of it is the player's");
    cv_cfg("off", "view = vj view\nvj_picture = terrain\nvj_pads = deck1\n"); cv_play(900);
    n0 = g_onkey_calls; for (int i = 1; i <= 4; i++) { vz_pad(1, i, 0); vz_pad(1, i, 2); vz_pad(1, i, 0); vz_pad(1, i, 1); vz_pad(1, i, 3); }      /* tapped, and held */
    CV(g_onkey_calls == n0 && CV_LOG("VISUALISER pads: deck 1"), "VH7 vj_pads = deck1: no hot cue of deck 1 reaches the player");
    vz_pad(2, 1, 0); vz_pad(2, 1, 2); CV(g_onkey_calls == n0 + 2, "VH8 deck 2's pads are still the player's");
    jf_play = jf_play2 = 0; cv_stat[0][1] = cv_stat[1][1] = 4; cv_play(3000);
    vz_pad(1, 3, 0); cv_play(400); cv_snap(a); cv_play(300); cv_snap(b); CV(cv_differ(a, b, 0, 58, 800, 356, 1) == 0, "VH9 pad 3 held: the picture stands still");
    vz_pad(1, 3, 2); cv_play(1500); cv_snap(b); CV(cv_differ(a, b, 0, 0, 800, 414, 1) > 100, "VH10 let go: it moves again");
    vz_pad(1, 1, 0); cv_play(500); cv_snap(b); vz_pad(1, 1, 2); cv_play(500); cv_snap(a);
    { int odd = vz_uneven(b), plain = vz_uneven(a); printf("INFO uneven points: %d mirrored, %d without\n", odd, plain); CV(odd * 20 < plain, "VH11 pad 1 held: left and right are mirrored, and only while it is held"); }
    n0 = g_onkey_calls; mk_key(0x4103, 1, 0, 0); vz_pad(1, 1, 0); vz_pad(1, 1, 2); mk_key(0x4103, 1, 2, 0); cv_play(900);
    CV(cv_says("vj_picture", "aurora") && g_onkey_calls == n0 + 2, "VH12 SHIFT + pad 1: aurora, and the menu's setting follows");
    /* a pad that is down while the view changes belongs to whoever got its press */
    vz_pad(1, 2, 0); cv_shift_browse(); n0 = g_onkey_calls; vz_pad(1, 2, 2); { int up = g_onkey_calls - n0; vz_pad(1, 2, 0); cv_shift_browse(); int m = g_onkey_calls; vz_pad(1, 2, 2);
      CV(up == 0 && g_onkey_calls == m + 1, "VH13 held across SHIFT + BROWSE: press and release always go to the same one"); }
    cv_shift_browse(); n0 = g_onkey_calls; vz_pad(1, 4, 0); vz_pad(1, 4, 2); CV(g_onkey_calls == n0 + 2, "VH14 the player's own screen is up: hot cues work"); cv_shift_browse();
    cv_menu(); cv_play(400); n0 = g_onkey_calls; vz_pad(1, 4, 0); vz_pad(1, 4, 2); cv_back(); cv_play(300); CV(cv_up(), "VH15 the MODS menu over it: opens and closes as before"); (void)n0;
    cv_cfg("off", "view = vj view\nvj_picture = swarm\nvj_tracks = off\nvj_pads = off\n"); cv_play(900); n0 = g_onkey_calls; vz_pad(1, 1, 0); vz_pad(1, 1, 2); CV(g_onkey_calls == n0 + 2 && CV_LOG("VISUALISER pads: off"), "VH16 vj_pads off again: the player's");
    cv_snap(a); { int text = 0; for (int y = 420; y < 478; y++) for (int x = 0; x < 800; x++) text += a[y * 800 + x] == 0xffff; CV(text < 200, "VH17 vj_tracks = off: no strip"); }
    /* INFO: the settings in a small panel on the picture */
#define VZ_WHITE() ({ int n_ = 0; cv_snap(a); for (int y = 92; y < 230; y++) for (int x = 494; x < 786; x++) n_ += a[y * 800 + x] == 0xffff || a[y * 800 + x] == 0xffdf; n_; })
#define VZ_INFO() (mk_key(0x0205, 0, 0, 0), cv_play(100), mk_key(0x0205, 0, 2, 0), cv_play(700))
    cv_cfg("off", "view = vj view\nvj_picture = lasers\nvj_tracks = off\n"); cv_play(5000); n0 = g_onkey_calls;
    { int before = VZ_WHITE(), with, after; VZ_INFO(); with = VZ_WHITE(); cv_beat(1);
      CV(with > before + 3000 && g_onkey_calls == n0 && CV_LOG("CDJVIEW_QUICK Sensitivity: HIGH") && cv_says("vj_sense", "high"), "VH19 INFO: a panel on the picture, open at the sensitivity; BEAT > takes the next, the menu follows, the player hears nothing");
#define VZ_LASERS() (!system("grep 'VISUALISER [a-z]*$' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q lasers"))
      mk_push(); cv_beat(1); CV(cv_says("vj_tracks", "on") && VZ_LASERS(), "VH20 push, BEAT >: TRACKS, and the picture stays");
      mk_turn(-1); cv_play(500); { int off = cv_says("vj_tracks", "off"), stays = VZ_LASERS(); mk_turn(1); cv_play(500); CV(off && stays && VZ_LASERS() && cv_says("vj_sense", "high") && cv_says("vj_tracks", "on"), "VH20b TURN changes the setting, off and on again, and no other picture comes while the panel is there"); }
      VZ_INFO(); after = VZ_WHITE(); CV(after < with - 3000 && cv_up(), "VH21 INFO again: gone"); VZ_INFO(); with = VZ_WHITE(); cv_play(7000); after = VZ_WHITE(); CV(with > before + 3000 && after > before + 3000, "VH22 left alone it stays"); cv_back(); cv_play(400); after = VZ_WHITE(); CV(after < with - 3000 && cv_up(), "VH22b BACK closes it, and the view stays"); }
#define VZ_TUNNEL() (!system("grep 'VISUALISER [a-z]*$' /dev/shm/extendrr/extendrr.log | tail -1 | grep -q tunnel"))
    /* DJing in it: PUSH puts both decks under the picture, and the hands are the DJ's */
    { static uint16_t c[CV_N]; cv_cfg("off", "view = vj view\nvj_picture = tunnel\nscreen_keys = extendrr\n"); jf_play = jf_play2 = 1; cv_stat[0][1] = cv_stat[1][1] = 2; cv_play(6500); cv_snap(a);
      n0 = g_onkey_calls; mk_push(); cv_play(300); int same = cv_says("vj_tracks", "on"); mk_turn(-1); cv_play(300); int none = same && cv_says("vj_tracks", "off"); mk_turn(1); mk_turn(1); cv_back(); cv_play(900); cv_snap(b); int band = 0, tile = 0; for (int y = 262; y < 350; y++) tile += b[y * 800 + 4] == b[262 * 800 + 4]; for (int x = 0; x < 800; x++) band += b[459 * 800 + x] == b[459 * 800];
      CV(g_onkey_calls == n0 && none && cv_says("vj_decks", "on") && CV_LOG("VJ_DECKS on") && tile > 60 && band > 500 && cv_differ(a, b, 0, 240, 800, 240, 1) > 60000, "VH23 PUSH: the settings on Tracks, TURN back: none, TURN on: FULL, the decks are under the picture, and the player hears nothing");
      cv_play(4500); cv_snap(b); cv_play(400); cv_snap(c); CV(cv_differ(b, c, 0, 0, 800, 240, 1) > 5000 && cv_differ(b, c, 52, 292, 744, 122, 1) > 2000, "VH24 the picture goes on above them, and both waveforms run");
      SC_MODE(0) = SC_MODE(1) = 0; n0 = g_onkey_calls; for (int d = 1; d <= 2; d++) for (int i = 1; i <= 4; i++) { vz_pad(d, i, 0); vz_pad(d, i, 2); } mk_key(0x4103, 1, 0, 0); vz_pad(1, 1, 0); vz_pad(1, 1, 2); mk_key(0x4103, 1, 2, 0);
      printf("INFO pads: %d calls\n", g_onkey_calls - n0);
      CV(g_onkey_calls == n0 + 20 && VZ_TUNNEL(), "VH25 every pad, with SHIFT too, is the player's, and the picture stays");
      n0 = g_onkey_calls; mk_key(0x4206, 1, 4, 1); cv_play(600); printf("INFO knob: %d calls, picture kept %d, zoom normal %d\n", g_onkey_calls - n0, VZ_TUNNEL(), cv_says("cdjview_zoom", "normal")); CV(g_onkey_calls == n0 && VZ_TUNNEL() && !cv_says("cdjview_zoom", "normal"), "VH26 the knob zooms the waveforms, as in CDJ View"); mk_key(0x4206, 1, 4, -1); cv_play(3000);
      mk_key(0x0205, 0, 0, 0); cv_play(100); mk_key(0x0205, 0, 2, 0); cv_play(700); int info = CV_LOG("CDJVIEW_INFO on"); cv_snap(c); for (int i = 0; i < 2; i++) { mk_key(0x0205, 0, 0, 0); cv_play(100); mk_key(0x0205, 0, 2, 0); cv_play(500); }
      CV(info && cv_up(), "VH27 INFO: the songs, not the picture's settings");
      cv_screen(1, 0); cv_play(500); int list = cv_boot(); cv_screen(0, 0); cv_play(900); cv_snap(c); tile = 0; for (int y = 262; y < 350; y++) tile += c[y * 800 + 4] == c[262 * 800 + 4];
      CV(list && cv_up() && tile > 60, "VH28 the song list and back: the decks are still there");
      W32(CV_MSG_DECK(0)) = 102; cv_play(400); cv_snap(c); int top = 0, own = cv_differ(b, c, 52, 270, 278, 22, 1); for (int i = 0; i < 40 * 800; i++) top += c[i] == 0xa000; W32(CV_MSG_DECK(0)) = 0; cv_play(500); printf("INFO error: %d of the title changed, %d red above\n", own, top); CV(own > 500 && top < 100, "VH29 E-8302 is said on that deck, not over the picture");
      n0 = g_onkey_calls; cv_mark(0);
      for (int i = 0; i < 30; i++) { cv_play(100); cv_snap(b); tile = 0; for (int y = 262; y < 350; y++) tile += b[y * 800 + 4] == b[262 * 800 + 4]; if (cv_says("vj_decks", "off") && CV_LOG("VJ_DECKS off") && tile < 60) break; }
      mk_key(0x4206, 1, 4, 1); cv_play(700);
      CV(g_onkey_calls == n0 && cv_says("vj_decks", "off") && CV_LOG("VJ_DECKS off") && tile < 60 && !VZ_TUNNEL(), "VH30 TRACK MARK: MINI, and the knob turns through the pictures"); }
    /* TRACK MARK does the same as the push. The settings line has it in CDJ View only */
    { static const char PIC[] = "view = vj view\nvj_picture = tunnel\nscreen_keys = extendrr\n"; cv_cfg("off", PIC); cv_play(4500); n0 = g_onkey_calls;
#define VZ_DECKS() (cv_play(900), cv_snap(b), cv_says("vj_decks", "on") && b[459 * 800 + 2] == b[459 * 800 + 700] && b[458 * 800 + 700] == b[478 * 800 + 700])
      cv_mark(0); int none = !VZ_DECKS() && cv_says("vj_tracks", "off"); cv_mark(0); int on = VZ_DECKS(); cv_mark(0); int off = !VZ_DECKS() && cv_says("vj_decks", "off") && cv_says("vj_tracks", "on");
      CV(none && on && off && g_onkey_calls == n0 && cv_up() && CV_LOG("PANEL TRACK MARK: tracks in VJ View"), "VH31 TRACK MARK: no tracks, FULL, MINI, and the player hears nothing");
      cv_mark(0); cv_mark(0); cv_mark(0); CV(!VZ_DECKS() && cv_says("vj_tracks", "on"), "VH32 three quick presses: as it was"); cv_mark(0); cv_mark(0); on = VZ_DECKS(); n0 = g_onkey_calls; cv_mark(1);
      CV(on && VZ_DECKS() && g_onkey_calls == n0 + 4, "VH33 SHIFT + TRACK MARK is the player's: it marks its recording, the decks stay");
      mk_key(0x020a, 0, 0, 0); mk_key(0x020a, 0, 2, 0); cv_play(600); cv_mark(0); cv_back(); cv_play(500); CV(cv_up() && CV_LOG("MENU_OPEN") && VZ_DECKS(), "VH34 the menu open: the key is not the decks', and they are there after it");
      cv_screen(1, 0); cv_play(500); int list = cv_boot(); cv_mark(0); cv_screen(0, 0); cv_play(900); CV(list && VZ_DECKS(), "VH35 the song list open: the same");
      vz_screen(-1); int away = cv_boot(); vz_screen(1); CV(away && VZ_DECKS(), "VH36 another screen and back: they stay as the DJ left them");
      bs_hold(640); cv_play(4800); int gone = cv_boot(); n0 = g_onkey_calls; cv_mark(0); int stock = g_onkey_calls - n0; bs_hold(640); cv_play(4800);
      CV(gone && stock == 2 && cv_up() && VZ_DECKS(), "VH37 both SHIFT keys: all of it off, TRACK MARK is the player's; both again: the view with its decks"); cv_mark(0); CV(!VZ_DECKS(), "VH38 and the key works as before"); }
    vz_cfg("off", "off"); cv_play(900); CV(cv_boot(), "VH18 off: the stock screen");
    system("grep -E 'VISUALISER|CDJVIEW' /dev/shm/extendrr/extendrr.log | tail -40 | cut -c1-160 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}

/* ExtendRR.txt from before there was `view`: `visual_old`. The same file with a `view` line: `visual_line` */
static int visual_old(int line)
{
    fails = 0;
    cv_setup(); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);
    cv_old = 1; cv_cfg("single", line ? "visualiser = terrain\nview = cdj\n" : "visualiser = terrain\n");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    if (line) {
        CV(cv_up() && CV_LOG("CDJVIEW_SHOWN single") && !CV_LOG("CDJVIEW_SHOWN visualiser") && CV_LOG("CDJVIEW_OLD .*its view line decides: cdj view"), "VL1 view = cdj, and both older settings on: CDJ View, and the log says why");
        CV(cv_says("view", "cdj view") && cv_says("cdjview_layout", "single") && cv_says("vj_picture", "terrain"), "VL2 the short name is written out, and the older settings still say how each looks");
        cv_cfg("single", "visualiser = terrain\nview = vj view\n"); cv_play(1000); CV(cv_up() && CV_LOG("VISUALISER terrain") && CV_LOG("CDJVIEW_SHOWN visualiser"), "VL3 view = vj view, live: VJ View, with that picture");
        cv_cfg("single", "visualiser = terrain\nview = vj view\nvj_picture = liquid\n"); cv_play(1000); CV(cv_up() && cv_says("vj_picture", "aurora") && CV_LOG("VISUALISER aurora"), "VL4 a picture there is no more: AURORA, and the menu says so");
        goto done;
    }
    CV(cv_up() && CV_LOG("CDJVIEW_SHOWN visualiser") && !CV_LOG("CDJVIEW_SHOWN single") && CV_LOG("CDJVIEW_OLD cdjview and visualiser are both on"), "VO1 an older file with both on: VJ View, and the log says that there is one screen");
    CV(cv_says("view", "vj view") && cv_says("vj_picture", "terrain") && cv_says("cdjview_layout", "single") && CV_LOG("VISUALISER terrain"), "VO2 the menu's settings say the same");
    cv_cfg("double", "visualiser = terrain\n"); cv_play(1000); CV(cv_up() && CV_LOG("CDJVIEW_SHOWN double") && cv_says("view", "cdj view") && CV_LOG("VISUALISER off"), "VO3 cdjview changes in the file: CDJ View, and the visualiser is off");
    cv_cfg("double", "visualiser = on\n"); cv_play(1000); CV(cv_says("view", "vj view") && cv_says("vj_picture", "auto") && CV_LOG("VISUALISER auto"), "VO4 visualiser = on: VJ View, AUTO as before");
    cv_cfg("double", "visualiser = off\n"); cv_play(1000); CV(cv_up() && cv_says("view", "cdj view"), "VO5 visualiser = off, and cdjview is still on in the file: CDJ View");
    cv_cfg("off", "visualiser = off\n"); cv_play(1000); CV(cv_boot() && cv_says("view", "player"), "VO6 both off: the player's own screen");
    cv_old = 0; cv_cfg("off", ""); cv_play(900); cv_cfg("off", "view = vj view\n"); cv_play(1000); CV(cv_up() && !system("grep VISUALISER /dev/shm/extendrr/extendrr.log | tail -1 | grep -q auto"), "VO7 a newer file: view = vj view, the picture it had last");
done:
    system("grep -E 'VISUALISER|CDJVIEW|SETTING' /dev/shm/extendrr/extendrr.log | tail -40 | cut -c1-200 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}

static int visual_mode(const char *mode)
{
    if (!strcmp(mode, "visual_hands")) return visual_hands();
    if (!strcmp(mode, "visual_old") || !strcmp(mode, "visual_line")) return visual_old(mode[7] == 'l');
    static uint16_t a[CV_N], b[CV_N];
    int refused = !strcmp(mode, "visual_refused");
    fails = 0;
    cv_setup();
    W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0);                  /* the PLAY screen is up */
    if (refused) W32(0x59a7c) = 0xe5902014;                         /* getPlayingPosition: one word not stock */
    vz_cfg(refused ? "auto" : "off", "off");
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    if (refused) {
        CV(CV_LOG("CDJVIEW_REFUSED PlayEngine::getPlayingPosition is not") && CV_LOG("MODULE visualiser REFUSED"), "VZR1 the position call is not stock: refused, and named");
        CV(!thread_named("xrr-cdjview") && cv_boot(), "VZR2 no thread, the plane untouched");
        cv_menu(); cv_play(400);
        CV(ffb_var.xres == 400 && ffb_x == 200, "VZR3 the MODS menu has the plane to itself as before");
        goto done;
    }
    CV(CV_LOG("MODULE visualiser READY") && !CV_LOG("VISUALISER") && !thread_named("xrr-cdjview") && cv_boot(), "VZ1 off: no log line, no thread, the plane never touched");
    vz_cfg("auto", "off"); cv_play(1500);
    CV(cv_up() && CV_LOG("VISUALISER auto") && CV_LOG("CDJVIEW_SHOWN visualiser"), "VZ2 auto: 800x480 at 0,0, opaque");
    cv_cfg("off", "view = vj view\n"); cv_play(900); CV(cv_up() && CV_LOG("VISUALISER aurora"), "VZ2b no picture chosen: AURORA");
    vz_cfg("auto", "off"); cv_play(900);
    cv_snap(a); cv_play(500); cv_snap(b);
    CV(vz_all(a, b) > 20000, "VZ3 it moves");
    { int n0 = w_calls; cv_play(200); CV(w_calls > n0, "VZ4 the player goes on drawing its own screen underneath"); }
    vz_cfg("terrain", "off"); cv_play(1200);
    CV(CV_LOG("VISUALISER terrain") && cv_up() && !CV_LOG("CDJVIEW_HIDDEN"), "VZ5 another scene: no gap, the plane stays up");
    /* it makes way */
    cv_screen(1, 0); cv_play(300);
    CV(cv_boot() && CV_LOG("CDJVIEW_HIDDEN another screen or the menu is up"), "VZ6 a list or the player's menu: the plane is given back");
    cv_screen(0, 0); cv_play(400);
    CV(cv_up(), "VZ7 back on the PLAY screen: it is there again by itself");
    W32(CV_MSG_STATUS) = 201; cv_play(300);
    CV(cv_boot() && CV_LOG("CDJVIEW_HIDDEN the player shows a message"), "VZ8 a warning: away at once");
    W32(CV_MSG_STATUS) = 0; cv_play(400);
    CV(cv_up(), "VZ9 the warning is gone: back");
    /* the knob */
    { int n = g_onkey_calls; mk_key(0x4206, 1, 4, 1); cv_play(500);
      CV(cv_says("vj_picture", "swarm") && CV_LOG("VISUALISER swarm") && g_onkey_calls == n, "VZ9b the knob turns to the next picture, the setting follows, the player does not get the turn");
      for (int i = 0; i < 8; i++) mk_key(0x4206, 1, 4, -1);        /* swarm is number 7, and PARTY comes before it */
      cv_play(500);
      CV(cv_says("vj_picture", "auto"), "VZ9c eight back: past all the others, PARTY too, to auto");
      cv_screen(1, 0); cv_play(300); n = g_onkey_calls; mk_key(0x4206, 1, 4, 1); cv_play(300);
      CV(g_onkey_calls == n + 1 && !system("test $(grep -c 'SETTING vj_picture' /dev/shm/extendrr/extendrr.log) -le 3"), "VZ9d with a list up the knob is the player's");
      cv_screen(0, 0); vz_cfg("terrain", "off"); cv_play(600); }
    /* the MODS menu over it */
    cv_menu(); cv_play(500); cv_snap(a); cv_play(300); cv_snap(b);
    CV(cv_up() && cv_differ(a, b, 200, 82, 400, 316, 0) > 5000 && cv_differ(a, b, 200, 82, 400, 316, 1) < 120000, "VZ10 the MODS menu is painted over it, and it goes on around the menu");
    cv_back(); cv_play(300);
    /* CDJ View and the visualiser take turns on one thread */
    int dark = ffb_darks; vz_cfg("off", "double"); cv_play(1000);
    CV(CV_LOG("CDJVIEW_SET double") && CV_LOG("CDJVIEW_SHOWN double") && CV_LOG("VISUALISER off") && cv_up(), "VZ11 CDJ View chosen meanwhile: it has the screen, and the visualiser is off");
    cv_cfg("double", "vj_picture = tunnel\n"); cv_play(1000);
    CV(!CV_LOG("VISUALISER tunnel") && cv_up(), "VZ12 a picture chosen meanwhile switches nothing on");
    vz_cfg("swarm", "double"); cv_play(1000);
    CV(CV_LOG("VISUALISER swarm") && CV_LOG("CDJVIEW_SHOWN visualiser") && cv_up(), "VZ13 on again: it takes CDJ View's place");
    CV(ffb_darks == dark, "VZ13b neither change gave the screen back in between: no flash of the player's own");
    /* both decks stop: the night sky, still moving */
    jf_play = jf_play2 = 0; cv_stat[0][1] = cv_stat[1][1] = 4; cv_play(5000); cv_snap(a); cv_play(1500); cv_snap(b);
    CV(cv_up() && vz_all(a, b) > 300, "VZ14 both decks paused: the idle picture, still alive");
    vz_cfg("off", "off"); cv_play(600);
    CV(cv_boot() && CV_LOG("CDJVIEW_OFF"), "VZ15 off: the stock screen, memory given back");
done:
    CV(CV_LOG("CORE_READY") && CV_LOG("MODULE rrfx ON"), "M4 core ready, other modules on");
    system("grep -E 'VISUALISER|CDJVIEW' /dev/shm/extendrr/extendrr.log | tail -30 | cut -c1-200 | sed 's/^/    | /'");
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
