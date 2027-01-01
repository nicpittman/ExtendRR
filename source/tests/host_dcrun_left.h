/* host_dcrun_left.h -- ExtendRR: while the hands are on deck 3 the whole left side is deck 3 (dc_left.c), for tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Each of the player's two channels is five numbers here (channel 2 is deck 4's side, host_dcrun_channel.h); the rule that keeps them is ../src/mods/automix/hold_core.h as it is, and hold.c's
 * own way around it. The hand moves in steps as a real one does, and each step that deck 1 hears as more than that is a jump.
 * Host lamp values are requested modes only: no physical colour or glow is tested here.
 */
#include <sys/wait.h>
#include "../src/mods/automix/fade.h"
#include "../src/mods/automix/hold.h"
static hold_ctl t_hs[2][HOLD_N] = { [0 ... 1] = { [0 ... HOLD_N - 1] = { HOLD_PASS, HOLD_UNSEEN, 0, 0 } } };
static unsigned t_pls[2][HOLD_N]; static volatile int t_refuse, t_age, t_jumps, t_lampis = -1, t_lamp2 = -1, t_ledtries, t_ledsets;          /* what the player has; the lamps' modes and the LED calls */
#define t_h t_hs[0]
#define t_pl t_pls[0]
#define HAS(i) hold_val(H_GET(t_pl[i]))
#define IS(i) ((int)H_GET(t_h[i].state))
#define TOLD(t) (!strcmp(word(), t))
int xrr_fade_init(void) { return t_refuse == 1 ? -1 : 0; }
int xrr_hold_init(void) { return t_refuse == 2 ? -1 : 0; }
static float has(int d, int i) { return hold_val(H_GET(t_pls[d][i])); }
int xrr_hold_these(int d, int c) { if (d < 0 || d > 1 || !t_mods) return -1; t_age = 0; for (int i = 0; i < HOLD_N; i++) if (c >> i & 1) hold_start(&t_hs[d][i], has(d, i)); return 0; }
void xrr_hold_free(int d) { for (int i = 0; i < HOLD_N; i++) hold_release(&t_hs[d][i], has(d, i)); }
void xrr_hold_ease(int d) { for (int i = 0; i < HOLD_N; i++) hold_ease(&t_hs[d][i], has(d, i)); }
void xrr_hold_alive(void) { if (!t_mods) { xrr_hold_ease(0); xrr_hold_ease(1); } t_age = 0; }
int xrr_hold_state(int d, int c) { return (int)H_GET(t_hs[d][c].state); }
float xrr_hold_value(int d, int c) { return has(d, c); }
float xrr_hold_hand(int d, int c) { unsigned h = H_GET(t_hs[d][c].hand); return h == HOLD_UNSEEN ? has(d, c) : hold_val(h); }
int xrr_leds_install(void) { t_ledtries++; return t_refuse == 3 ? -1 : 0; }
void xrr_led_set(unsigned id, int mode, int period, long ms) { (void)period; (void)ms; t_ledsets++; if (id == LED_PHONES_CUE) t_lampis = mode; if (id == LED_PHONES_CUE + XRR_LED_RIGHT) t_lamp2 = mode; }

static void sound(int ms)                        /* the player's audio thread: blocks of 64 samples */
{
    for (int b = ms * 441 / 640; b > 0; b--) {
        int busy = 0; float to;
        for (int d = 0; d < 2; d++) for (int i = 0; i < HOLD_N; i++) { int s = xrr_hold_state(d, i); if (s == HOLD_HELD || s == HOLD_WAIT) busy = 1; else if (s == HOLD_BACK && hold_tick(&t_hs[d][i], has(d, i), 64, &to)) { if (to > has(d, i) + .01f || to < has(d, i) - .01f) t_jumps++; H_PUT(t_pls[d][i], hold_bits(to)); } }
        if (busy && __atomic_add_fetch(&t_age, 64, __ATOMIC_SEQ_CST) > HOLD_LEASE) { xrr_hold_ease(0); xrr_hold_ease(1); }
    }
}
static void at_(int d, int i, float v) { float was = has(d, i); if (hold_event(&t_hs[d][i], v)) { if (v > was + .07f || v < was - .07f) t_jumps++; H_PUT(t_pls[d][i], hold_bits(v)); } }
static void at(int i, float v) { at_(0, i, v); }
static void moves_(int d, int i, float v) { float a = xrr_hold_hand(d, i), way = v > a ? v - a : a - v; int n = 1 + (int)(way / .05f); for (int k = 1; k <= n; k++) { at_(d, i, k == n ? v : a + (v - a) * (float)k / (float)n); polls(20); sound(20); } polls(40); }
static void moves(int i, float v) { moves_(0, i, v); }
static int stays(int i, float v) { float d = HAS(i) - v; return d < 1e-6f && d > -1e-6f; }
static void desk_1(void) { static const float V[HOLD_N] = { .38f, .5f, .5f, .5f, 1.f }; for (int d = 0; d < 2; d++) for (int i = 0; i < HOLD_N; i++) { H_PUT(t_hs[d][i].state, HOLD_PASS); H_PUT(t_hs[d][i].hand, HOLD_UNSEEN); H_PUT(t_pls[d][i], hold_bits(V[i])); } }          /* as in the log of 25 December 2026 */
static int as_was(void) { return stays(0, .38f) && stays(1, .5f) && stays(2, .5f) && stays(3, .5f) && stays(4, 1.f); }
static int all(int s) { int n = 1; for (int i = 0; i < HOLD_N; i++) n &= IS(i) == s; return n; }
static int loose(void) { int n = 1; for (int i = 0; i < HOLD_N; i++) n &= IS(i) != HOLD_HELD && IS(i) != HOLD_WAIT; return n; }          /* nothing waits for a place that no picture shows */
static int press(unsigned id, unsigned ch) { uint8_t b[32] = { 0 }; int k = t_key(id, ch, RRP_OP_DOWN, b); return k + 2 * t_key(id, ch, RRP_OP_UP, b); }
static void deck12(int ms) { if (press(RRP_KEY_DECKSELECT, 0) != 3) t_act = !t_act; polls(ms); }          /* what deck 3 does not keep the player does: from deck 1 to 2, and back */
static void to_deck(int want) { for (int k = 0; k < 4 && (want == 3 ? LK(D3.h.side) != DC_SIDE : LK(D3.h.side) == DC_SIDE || t_act); k++) deck12(80); polls(60); }
static float vol3(void) { E_IN; float v = X.vol; E_OUT; return v; }
static int in_room(void) { E_IN; int r = X.i.state == XD_PLAYING && X.want & XD_MIX && X.fader > 0; E_OUT; return r; }
static int near(float a, float b) { return a - b < .011f && b - a < .011f; }

/* The player's code is not the known one: before anything else, in a process of its own, for what was refused stays so */
static int left_refused(void)
{
    int st = 0; fflush(stdout); pid_t p = fork();
    if (!p) {
        t_lampis = t_lamp2 = XRR_LED_STOCK; t_refuse = 2; clock_before(600000); library(); deckc_init(); desk_1(); set("mix"); set_fader("fader 1"); cross(0); polls(900); song_on_3(); key(RRP_KEY_PLAY, 0); comes_in(); through(0, 700);
        E_IN; float f = X.fader; E_OUT; CHECK(LK(DS.fader) == DC_F_LEFT && f > .5f && all(HOLD_PASS) && LK(D3.in.strip) && press(RRP_KEY_HPCUE, 1) == 3 && t_lampis == XRR_LED_ON, "DS0 the player's code is not the known one: the crossfader is its volume as before and FADER 1 and the knobs stay deck 1's, but CUE 1 and its lamp follow deck 3");
        t_mods = 0; is_down(6000); CHECK(t_lampis == XRR_LED_STOCK, "DS0 all mods off after a refused fader setup: CUE 1's lamp returns to stock");
        t_mods = 1; set("off"); is_down(6000); char f_[128]; snprintf(f_, sizeof f_, "%s/ANLZ0000.DAT", t_dir); unlink(f_); rmdir(t_dir); _exit(fails != 0);
    }
    if (p < 0 || waitpid(p, &st, 0) < 0 || !WIFEXITED(st) || WEXITSTATUS(st)) return 3;
    fflush(stdout); p = fork();
    if (!p) {
        t_lampis = t_lamp2 = XRR_LED_STOCK; t_refuse = 3; clock_before(600000); library(); deckc_init(); desk_1(); set("mix"); set_fader("left"); polls(900); song_on_3(); polls(100);
        int took = press(RRP_KEY_HPCUE, 1);
        CHECK(t_lampis == XRR_LED_STOCK && took == 3 && t_ledtries == 1 && t_ledsets == 0, "DS0 LED hook refused: CUE still works, the lamp stays stock, and no override is attempted");
        polls(600); CHECK(t_ledtries == 1, "DS0 and the refused LED hook is not asked again on every look");
        t_mods = 0; is_down(6000); CHECK(t_lampis == XRR_LED_STOCK, "DS0 all mods off after a refused LED setup: the lamp was never ours");
        set("off"); is_down(6000); char f_[128]; snprintf(f_, sizeof f_, "%s/ANLZ0000.DAT", t_dir); unlink(f_); rmdir(t_dir); _exit(fails != 0);
    }
    if (p < 0 || waitpid(p, &st, 0) < 0 || !WIFEXITED(st)) return 3;
    return WEXITSTATUS(st);
}
static void from_zero(const char *mode, const char *fader) { set("off"); is_down(6000); t_mods = 1; t_cue = -1; t_lock = 0; t_act = 0; __atomic_store_n(&t_level[0], 256, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[1], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST); __atomic_store_n(&t_plays[1], 0, __ATOMIC_SEQ_CST); desk_1(); t_jumps = 0; set_decks(3); set_fader(fader); cross(0); set(mode); polls(700); if (mode[0] == 'm') xrr_deckc_show(3); }
static void its_song(void) { struct xd_info i = { 0 }; xrr_deckc_list_load(0); polls(300); xd_get(0, &i); for (int n = 0; n < 20 && (i.state != XD_READY || i.id != 11); n++) { xrr_deckc_list_load(0); polls(300); xd_get(0, &i); } }

static void left_side(void)
{
    int n; float f;
    /* in the order of the log: load, PLAY, FADER 1, the EQ, DECK 1/2, back */
    from_zero("mix", "fader 1"); CHECK(LK(DS.fader) == DC_F_ONE && all(HOLD_PASS), "DS1 fader 1: FADER 1 is its volume; with the hands on deck 1 nothing is taken");
    set_fader("fader"); polls(60); CHECK(LK(DS.fader) == DC_F_ONE, "DS1 the word of the first versions: the same"); its_song();
    CHECK(LK(D3.h.side) == DC_SIDE && all(HOLD_HELD) && as_was(), "DS2 a song goes on deck 3: the hands are on it, all five are its own, deck 1 keeps what it had");
    key(RRP_KEY_PLAY, 0); comes_in(); CHECK(!in_room() && LK(D3.in.xf) == DC_XF_LOCKED, "DS2 PLAY: it plays, and nobody in the room hears it");
    moves(HOLD_FADER, .6f); CHECK(!in_room() && as_was() && TOLD("FIRST: FADER 1 ALL THE WAY DOWN"), "DS3 FADER 1 stands up, for it was deck 1's: no sound yet, and it says that it wants to be down once");
    moves(HOLD_FADER, 0.f); CHECK(!in_room() && !LK(lh_waits(&D3.st, LH_FADER)), "DS3 down: it has it"); moves(HOLD_FADER, .7f); f = faded(); CHECK(in_room() && near(f, lh_volume(.7f)) && as_was(), "DS3 and up: the room hears deck 3; deck 1 is as loud as before");
    moves(HOLD_LOW, .1f); CHECK(near(t_eq[0], dc_eq_gain(.1f)) && as_was(), "DS4 LOW 1: deck 3's bass goes, deck 1's stays"); moves(HOLD_MID, .3f); moves(HOLD_HI, .8f);
    CHECK(near(t_eq[1], dc_eq_gain(.3f)) && near(t_eq[2], dc_eq_gain(.8f)) && as_was(), "DS4 MID 1 and HI 1 the same: MID is new for it");
    f = vol3(); moves(HOLD_TRIM, .45f); CHECK(vol3() == f && TOLD("TRIM 1: FIRST RIGHT TO THE MIDDLE"), "DS5 TRIM 1 stood left of the middle: nothing yet, and which way"); moves(HOLD_TRIM, .7f); CHECK(near(vol3(), f * dc_eq_gain(.7f)) && as_was(), "DS5 over the middle: it is deck 3's TRIM");
    E_IN; n = X.jumps; E_OUT; f = faded(); float had[3] = { t_eq[0], t_eq[1], t_eq[2] };
    to_deck(1); CHECK(LK(D3.h.side) != DC_SIDE && as_was() && faded() == f && t_eq[0] == had[0] && t_eq[1] == had[1] && t_eq[2] == had[2] && in_room(), "DS6 DECK 1/2, the hands on deck 1: both sound on as they were");
    CHECK(IS(HOLD_FADER) == HOLD_WAIT && LK(D3.in.wait1) & 1 << HOLD_FADER, "DS6 FADER 1 stands at 700, deck 1 has 1000: it waits"); moves(HOLD_FADER, .85f); CHECK(as_was() && faded() == f && TOLD("FADER 1: FIRST UP TO WHERE DECK 1 HAS IT"), "DS6 moved: it says which way it has to go, and neither deck changes");
    moves(HOLD_FADER, 1.f); CHECK(IS(HOLD_FADER) == HOLD_PASS && !(LK(D3.in.wait1) & 1 << HOLD_FADER), "DS6 there: it is deck 1's again"); moves(HOLD_FADER, .5f); CHECK(stays(HOLD_FADER, .5f) && faded() == f, "DS6 and works it; deck 3 stays where it was");
    to_deck(3); CHECK(all(HOLD_HELD) && LK(lh_waits(&D3.st, LH_FADER)) && !LK(lh_waits(&D3.st, LH_LOW)) && faded() == f, "DS7 back on deck 3: its fader is at 700, the hand at 500, so that waits; LOW 1 was not moved and has it at once"); moves(HOLD_FADER, .6f); CHECK(faded() == f && TOLD("FADER 1: FIRST UP TO WHERE DECK 3 HAS IT"), "DS7 it says which way");
    moves(HOLD_FADER, .9f); CHECK(near(faded(), lh_volume(.9f)) && stays(HOLD_FADER, .5f), "DS7 past that place: it has it, deck 1 stays at 500"); E_IN; CHECK(!t_jumps && X.jumps == n, "DS8 in all that neither deck 1 nor deck 3 made a jump"); E_OUT;
    /* DECK 1/2 21 times in a row, as in the log: the picture, the keys and the knobs always say the same deck */
    int same = 1, threes = 0, row = 1; for (int k = 0; k < 21; k++) {
        deck12(k % 3 ? 80 : 250); int on3 = LK(D3.h.side) == DC_SIDE, ok = 0, look = 0; struct desk d; threes += on3;
        for (; look < 30 && !ok; look++) { d = t_desk; ok = on3 == (IS(HOLD_FADER) == HOLD_HELD) && on3 == (d.left == 3) && on3 == (t_lampis == XRR_LED_ON || t_lampis == XRR_LED_DARK) && d.row; if (!ok) polls(10); }          /* the screen comes 25 times a second */
        if (!ok) printf("    press %d: hands on 3 %d, screen %d row %d, fader %d, lamp %d\n", k, on3, d.left, d.row, IS(HOLD_FADER), t_lampis);
        same &= ok; row &= d.row;
    }
    CHECK(same && row && threes == 7, "DS9 DECK 1/2 21 times: 7 times it is deck 3, and at each press the screen, FADER 1 and CUE's lamp say the same"); if (!same || !row || threes != 7) printf("    same %d row %d threes %d\n", same, row, threes);
    CHECK(stays(HOLD_FADER, .5f) && near(faded(), lh_volume(.9f)), "DS9 and neither deck's volume moved");
    /* its CUE */
    to_deck(3); int on = LK(D3.phones); CHECK(on && t_lampis == XRR_LED_ON, "DS10 CUE of channel 1 is lit: deck 3 is in the headphones"); CHECK(press(RRP_KEY_HPCUE, 1) == 3, "DS10 CUE 1 does not reach deck 1"); polls(60); E_IN; n = X.want & XD_PHONES; E_OUT; CHECK(!LK(D3.phones) && !n && t_lampis == XRR_LED_DARK, "DS10 it is out of the headphones, the lamp is off");
    press(RRP_KEY_HPCUE, 1); polls(60); CHECK(LK(D3.phones), "DS10 again: in them"); CHECK(!press(RRP_KEY_HPCUE, 2), "DS10 CUE 2 is deck 2's"); to_deck(1); CHECK(!press(RRP_KEY_HPCUE, 1) && t_lampis == XRR_LED_STOCK && LK(D3.phones), "DS10 the hands on deck 1: CUE 1 and its lamp are deck 1's");
    /* another song, a fault: from the bottom again */
    to_deck(3); n = loads(); xrr_deckc_list_load(0); polls(300); CHECK(loads() == n && in_room() && TOLD("THE ROOM HEARS IT: FADE IT OUT FIRST"), "DS11 the room hears it on FADER 1: no other song goes over it");
    moves(HOLD_FADER, 0.f); key(RRP_KEY_CUE, 0); polls(100); moves(HOLD_FADER, .6f); its_song(); CHECK(loads() > n && faded() == 0 && LK(lh_waits(&D3.st, LH_FADER)), "DS11 the next song: its fader is down, although the hand has FADER 1 at 600"); key(RRP_KEY_PLAY, 0); comes_in(); moves(HOLD_FADER, .95f); CHECK(!in_room(), "DS11 and it has to be down once"); moves(HOLD_FADER, 0.f); moves(HOLD_FADER, .8f); CHECK(in_room(), "DS11 then it comes");
    __atomic_store_n(&t_gap, 9000, __ATOMIC_SEQ_CST); polls(900); __atomic_store_n(&t_gap, 9000, __ATOMIC_SEQ_CST); polls(400); moves(HOLD_FADER, .9f); CHECK(LK(D3.halted_at) && faded() == 0 && stays(HOLD_FADER, .5f), "DS11 two gaps, the second while it loops: it stops, FADER 1 does not bring it back, deck 1 is not touched");
}
/* what may happen around it. In each the sound of deck 1 stays, and nothing is left that waits without a word */
static void comes_up(void) { its_song(); key(RRP_KEY_PLAY, 0); comes_in(); moves(HOLD_FADER, 0.f); moves(HOLD_FADER, .6f); moves(HOLD_LOW, .2f); }
static void let_go(const char *how)
{
    char t[200]; int ok = as_was(); sound(3000); ok &= as_was() && loose();
    snprintf(t, sizeof t, "DS12 %s: deck 1 as it was, no control waits (%d %d %d %d %d)", how, IS(0), IS(1), IS(2), IS(3), IS(4)); CHECK(ok, t);
    t_jumps = 0; float h = xrr_hold_hand(0, HOLD_FADER); at(HOLD_FADER, h + .005f); sound(100); ok = as_was(); at(HOLD_FADER, h + .05f); sound(100); float a = HAS(HOLD_FADER); sound(2000); ok &= a > .85f && a < 1.f && stays(HOLD_FADER, h + .05f) && !t_jumps && IS(HOLD_FADER) == HOLD_PASS;
    snprintf(t, sizeof t, "DS12 %s: the next hand on FADER 1 has it, sliding there from where deck 1 was", how); CHECK(ok, t);
}
static void left_around(void)
{
    from_zero("mix", "fader"); comes_up(); CHECK(in_room() && as_was(), "DS12 deck 3 is in the mix"); set("off"); is_down(6000); let_go("deck 3 switched off");
    from_zero("mix", "fader"); comes_up(); t_mods = 0; is_down(6000); let_go("all mods off"); t_mods = 1;
    from_zero("mix", "fader"); comes_up(); t_auto[0] = 1; polls(300); CHECK(in_room() && as_was(), "DS12 Automix is switched on while the room hears deck 3: that is not cut"); moves(HOLD_FADER, 0.f); polls(300); CHECK(dk_state == UP && t_auto[0], "DS12 faded out: deck 3 stays on, Automix too"); t_auto[0] = 0; polls(60);
    /* our thread stands still for two seconds, and goes on */
    from_zero("mix", "fader"); comes_up(); dc_lock(0); usleep(30000); sound(1900); int held = all(HOLD_HELD); sound(300); int ok = held && loose() && as_was(); at(HOLD_LOW, .25f); sound(600); float low = HAS(HOLD_LOW); dc_unlock();
    CHECK(ok && low < .5f, "DS13 deck 3's thread stands still: after two seconds the audio thread lets them go by itself, deck 1 as it was"); polls(100); CHECK(all(HOLD_HELD) && stays(HOLD_FADER, 1.f), "DS13 it goes on: they are deck 3's again, for its screen says so"); moves(HOLD_FADER, .5f); CHECK(stays(HOLD_FADER, 1.f) && near(faded(), lh_volume(.5f)), "DS13 one fader never moves two decks");
    /* its song goes over to deck 1: that one needs its own fader */
    from_zero("mix", "fader"); comes_up(); __atomic_store_n(&t_plays[0], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[0], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_plays[1], 1, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[1], 256, __ATOMIC_SEQ_CST); polls(100); float f = faded(); sync_held(); polls(100);
    CHECK(m_deck == 0 && IS(HOLD_FADER) != HOLD_HELD && LK(D3.h.side) == DC_SIDE && faded() == f && as_was(), "DS14 SYNC held, deck 1 takes the song: FADER 1 is deck 1's for that, deck 3 stays as loud as it was");
    dc_move_off(); dc_lock(0); dc_move_seen(); dc_unlock();
    polls(200); CHECK(all(HOLD_HELD), "DS14 called off: it is deck 3's again");
    from_zero("mix", "fader"); comes_up(); sync_held(); polls(100); CHECK(m_deck == 1 && all(HOLD_HELD), "DS14 deck 2 takes it: the left side stays deck 3's"); dc_move_off(); dc_lock(0); dc_move_seen(); dc_unlock(); polls(100);
    /* the three old ways, with a song that really has the side's mixer place */
    from_zero("mix", "left"); __atomic_store_n(&t_plays[0], 0, __ATOMIC_SEQ_CST); __atomic_store_n(&t_level[0], 0, __ATOMIC_SEQ_CST); its_song(); key(RRP_KEY_PLAY, 0); comes_in(); moves(HOLD_FADER, .6f); CHECK(stays(HOLD_FADER, .6f) && IS(HOLD_FADER) == HOLD_PASS && IS(HOLD_LOW) == HOLD_HELD && !in_room(), "DS15 LEFT, as before: FADER 1 stays deck 1's; the knobs go with the hands"); through(0, 700); CHECK(in_room() && stays(HOLD_FADER, .6f), "DS15 the crossfader brings deck 3 in"); moves(HOLD_MID, .2f); CHECK(near(t_eq[1], dc_eq_gain(.2f)) && stays(HOLD_MID, .5f), "DS15 MID 1 is deck 3's");
    set_fader("empty"); polls(200); int empty_cue_ = press(RRP_KEY_HPCUE, 1);
    CHECK(LK(D3.in.seat) == 0 && empty_cue_ == 3, "DS15 EMPTY, assigned: the channel is not taken, but deck 3's CUE follows the hands");
    polls(60); CHECK(t_lampis == XRR_LED_DARK, "DS15 EMPTY, assigned: its lamp goes dark when CUE is off");
    to_deck(1); polls(60); CHECK(!press(RRP_KEY_HPCUE, 1) && t_lampis == XRR_LED_STOCK, "DS15 EMPTY, back: CUE and its lamp are the real deck's at once");
    to_deck(3); polls(60); CHECK(press(RRP_KEY_HPCUE, 1) == 3, "DS15 EMPTY, assigned again: CUE is deck 3's");
    from_zero("mix", "right"); cross(1000); its_song(); key(RRP_KEY_PLAY, 0); comes_in(); through(1000, 300); CHECK(in_room() && IS(HOLD_FADER) == HOLD_PASS && IS(HOLD_HI) == HOLD_HELD, "DS15 RIGHT the same from the other end");
    /* only in the headphones */
    /* the headphones mode is gone: with its old word in ExtendRR.txt the deck is in the mix as always */
    from_zero("headphones", "fader"); its_song(); key(RRP_KEY_PLAY, 0); comes_in(); moves(HOLD_FADER, 0.f); moves(HOLD_FADER, .7f); E_IN; ok = (X.want & XD_MIX) != 0; E_OUT; CHECK(ok, "DS16 deckc = headphones of an older version: FADER 1 opens it into the room"); CHECK(X.bad == 0, "DS16 nobody asked for one");
    set("off"); is_down(6000); t_fader[0] = 0; set_fader("left"); cross(500);
}
/* Its end falls between two lines of teach_poll(): that one waits for the lock, somebody else has it, and just then the last step is done or BACK pressed */
static volatile int g_has, g_how;
static void *has_the_lock(void *a) { dc_lock(0); g_has = 1; usleep(300000); __atomic_store_n(&D3.teach_over, g_how, __ATOMIC_SEQ_CST); usleep(20000); dc_unlock(); return a; }
static void lesson_ends_in_the_gap(void)
{
    for (int how = 1; how <= 2; how++) {
        from_zero("off", "fader"); t_teach_on = 1; polls(900); int ok = LK(D3.teach.on); pthread_t t; g_has = 0; g_how = how; pthread_create(&t, NULL, has_the_lock, NULL); while (!g_has) usleep(1000);
        deckc_poll(); pthread_join(t, NULL); int over = UNTIL(!t_teach_on && !LK(D3.teach.on)); polls(900);
        CHECK(ok && over && (how == 2 ? dk_mode == DC_MIX && !strcmp(t_set, "mix") && !in_room() : dk_state == DOWN), how == 2 ? "DS19 the last step is done while the lesson is being looked after: it ends all the same, deck 3 stays on, in the mix and silent" : "DS19 BACK in that same moment: it ends, and deck 3 is off as before");
        t_teach_on = 0; set("off"); is_down(6000);
    }
}
/* "Show me how" with FADER 1 and LOW 1 */
static void left_lesson(void)
{
    from_zero("off", "fader"); int heard = X.heard; t_teach_on = 1; polls(900); its_song(); int ok = step_at(TEACH_PLAY, 0); key(RRP_KEY_PLAY, 0);
    for (int n = 0; n < 120 && LK(D3.teach.t.step) != TEACH_FADER; n++) polls(LK(D3.teach.t.step) == TEACH_TIME ? 1000 : 100);
    if (LK(D3.teach.t.step) != TEACH_FADER) printf("    step %d wait %d done %d, state %d, mode %d\n", LK(D3.teach.t.step), LK(D3.teach.t.wait), LK(D3.teach.t.done), state3(), dk_mode);
    CHECK(LK(D3.teach.t.step) == TEACH_FADER && LK(D3.teach.t.one) && UNTIL(LK(D3.teach.t.wait) == TW_DOWN), "DS18 Show me how: to the fader, and that is FADER 1: first all the way down");
    moves(HOLD_FADER, 0.f); moves(HOLD_FADER, .7f); int pct = LK(D3.teach_pct); ok = step_at(TEACH_BASS, 0); E_IN; int none = X.fader == 0 && X.heard == heard && !(X.want & XD_MIX); E_OUT; CHECK(ok && none && pct > 50 && as_was(), "DS18 down and up: the page shows it, the room hears nothing, deck 1 as it was");
    moves(HOLD_LOW, 0.f); moves(HOLD_LOW, .5f); ok = step_at(TEACH_OUT, 0); CHECK(ok, "DS18 LOW 1 off and on: the next step"); moves(HOLD_FADER, 0.f); ok = step_at(TEACH_BACK, 0); CHECK(ok, "DS18 FADER 1 down: the last step");
    to_deck(1); for (int n = 0; n < 80 && t_teach_on; n++) { later(100); polls(50); } polls(300); CHECK(!t_teach_on && !LK(D3.teach.on) && as_was() && X.bad == 0, "DS18 the left side is deck 1 again: all done, nobody asked for a way to the speakers"); set("off"); is_down(6000); set_fader("left"); cross(500);
}
/* the hand and the sound beside all the other threads */
static _Atomic int g_turns;
static void *strip_thread(void *a)
{
    unsigned s = 31; (void)a;
    while (!g_stop) { int i = (int)(rnd(&s) % HOLD_N); float to = (float)(rnd(&s) % 101) / 100.f, from = xrr_hold_hand(0, i); int n = 1 + (int)((to > from ? to - from : from - to) / .05f); for (int k = 1; k <= n && !g_stop; k++) { at(i, from + (to - from) * (float)k / (float)n); sound(3); usleep(1500); } if (t_key && rnd(&s) % 9 == 0) press(RRP_KEY_HPCUE, 1 + rnd(&s) % 2); g_turns++; }
    return NULL;
}
static void left_after(void) { char t[120]; int j = t_jumps; sound(3000); snprintf(t, sizeof t, "DS17 %d turns beside all other threads: deck 1 never made a jump (%d), and nothing waits after that", g_turns, j); CHECK(g_turns > 20 && !j && loose(), t); }
