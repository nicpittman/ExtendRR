/* host_dcrun_heard.h -- ExtendRR: the lights of the left side while it is deck 3's, its headphones CUE near full volume, and the deck of that
 * side which sounds in the room although the hands are on the other one (dc_led.c, dc_heard.c), for tests/host_dcrun_test.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * With VINYL or DECK 1/2 on deck 3 no light may still show deck 1, and nothing sounds without a word.
 */
/* one round of the player's lights: PLAY CUE SYNC MASTER MASTER-TEMPO LOOP-IN LOOP-OUT RELOOP; - = left as the player has it, * = it flashes */
static const char *deck_l(int ch)
{
    static char o[16]; static const uint8_t ID[] = { 1, 2, 4, 5, 6, 7, 8, 9 }; lights(ch);
    for (int i = 0; i < 8; i++) { int s = l_st[ID[i]]; o[i] = s < 0 ? '-' : s == 2 ? '*' : (char)('0' + s); }
    o[8] = 0; return o;
}
static int vinyl_l(void) { lights(1); return l_st[3]; }          /* -1 = the player's own, 2 = it flashes */
#define LIT(t) UNTIL(!strcmp(deck_l(1), t))
#define SEES(t, msg) do { char m_[200]; int ok_ = LIT(t); snprintf(m_, sizeof m_, "%s (%s)", msg, deck_l(1)); CHECK(ok_, m_); } while (0)
static int hears(void) { E_IN; int n = X.want & XD_PHONES; E_OUT; return n != 0; }          /* the headphones get deck 3 */
static int cue_l(void) { return t_lampis == XRR_LED_ON; }

static struct hd_rest rests(void) { return LK(D3.in.rest); }

static void lights_of_3(void)
{
    from_zero("mix", "fader"); t_cueoff = 0; its_song(); to_deck(3); polls(100); struct xd_info i;
    SEES("*1100110", "H1 its song stands at its cue point, deck 1 plays: PLAY flashes, CUE and SYNC are on, MASTER is dark"); CHECK(!strcmp(deck_l(2), "--------"), "H1 the lights of deck 2 are the player's");
    key(RRP_KEY_PLAY, 0); comes_in(); SEES("11100110", "H2 it plays, in sync with deck 1: PLAY and SYNC are on");
    { uint8_t b[32] = { 0 }; float v = 0.f; memcpy(b + RRP_KEY_TEMPO_AT, &v, 4); t_key(RRP_KEY_TEMPO, 1, RRP_OP_ANALOG, b); v = 0.1f; memcpy(b + RRP_KEY_TEMPO_AT, &v, 4); t_key(RRP_KEY_TEMPO, 1, RRP_OP_ANALOG, b); }
    SEES("11000110", "H2 the TEMPO slider: not in sync any more, SYNC is dark"); sync_key(1); polls(60); sync_key(0); SEES("11100110", "H2 SYNC tapped: it is on again");
    key(RRP_KEY_BEATLOOP, 0); key(RRP_KEY_PAD1 + 1, 0); SEES("11100**1", "H3 a loop runs: LOOP IN and LOOP OUT flash, RELOOP is on"); key(RRP_KEY_RELOOP, 0); SEES("11100111", "H3 out of it: one can go back into it");
    key(RRP_KEY_PLAY, 0); SEES("**100111", "H4 PLAY again: it stands beside its cue point, PLAY and CUE flash"); key(RRP_KEY_CUE, 0); polls(80);
    int had = LK((int)D3.in.mt); key(RRP_KEY_MASTERTEMPO, 0); UNTIL(LK((int)D3.in.mt) != had); char want[12]; snprintf(want, sizeof want, "%d", !had); polls(60); xd_get(0, &i); deck_l(1); CHECK(LK((int)D3.in.mt) != had && l_st[6] == !had && i.master_tempo == !had, "H5 MASTER TEMPO: its light goes with deck 3's");
    to_deck(1); CHECK(!strcmp(deck_l(1), "--------") && t_lampis == XRR_LED_STOCK, "H6 the hands on deck 1: every light is the player's at once");
    to_deck(3); CHECK(deck_l(1)[0] == '*' && t_lampis != XRR_LED_STOCK, "H6 VINYL or DECK 1/2 again: deck 3's");
    { uint8_t c[32] = { 0 }; t_key(RRP_KEY_SHIFT, 1, RRP_OP_DOWN, c); t_key(RRP_KEY_LOAD, 1, RRP_OP_DOWN, c); UNTIL(now3().state == XD_EMPTY); t_key(RRP_KEY_LOAD, 1, RRP_OP_UP, c); t_key(RRP_KEY_SHIFT, 1, RRP_OP_UP, c); t_to = NULL; polls(100); }
    to_deck(3); SEES("00000000", "H7 no song on it, the hands on it: they are dark"); CHECK(t_lampis == XRR_LED_DARK, "H7 headphones CUE too, whatever deck 1's is");
}
/* near full volume it leaves the headphones by itself */
static void cue_at_full(const char *fader, void (*to)(int))
{
    char t[200]; int cross = !strcmp(fader, "left");
    #define SAY_(...) (snprintf(t, sizeof t, __VA_ARGS__), t)
    from_zero("mix", fader); t_cueoff = 1; its_song(); to_deck(3); key(RRP_KEY_PLAY, 0); comes_in(); to(0); to(700);
    CHECK(in_room() && hears() && cue_l(), SAY_("H8 %s: half way up it is in the headphones and in the room, CUE is lit", fader)); to(1000); CHECK(UNTIL(!hears() && !cue_l()) && in_room() && !LK(D3.phones), SAY_("H8 %s: all the way up it leaves the headphones, CUE goes dark, the room hears it on", fader));
    int n = 0; for (int k = 0; k < 12; k++) { to(k & 1 ? 930 : 990); polls(30); n += hears(); } CHECK(!n, SAY_("H8 %s: the fader trembles near the top: it stays out, no flicker", fader));
    to(600); CHECK(UNTIL(hears() && cue_l()), SAY_("H8 %s: on the way down it is in the headphones again", fader));
    to(1000); UNTIL(!hears()); press(RRP_KEY_HPCUE, 1); CHECK(UNTIL(hears()), SAY_("H9 %s: CUE pressed by hand at full volume: it is in the headphones", fader)); to(700); to(1000); polls(200); CHECK(hears() && cue_l(), SAY_("H9 %s: and the hand's word stays, also for another push", fader));
    to(0); to(1000); CHECK(UNTIL(!hears()), SAY_("H9 %s: the fader was down: the next push does it again", fader)); to(0); CHECK(UNTIL(hears()), SAY_("H9 %s: down: in the headphones", fader));
    press(RRP_KEY_HPCUE, 1); UNTIL(!hears()); to(1000); to(600); polls(100); CHECK(!hears(), SAY_("H9 %s: CUE was off by hand: no push and no way down puts it on", fader)); to(0); press(RRP_KEY_HPCUE, 1); UNTIL(hears());
    t_cueoff = 0; polls(300); to(1000); polls(200); CHECK(hears(), SAY_("H10 %s: the setting off: it stays in the headphones", fader)); t_cueoff = 1; CHECK(UNTIL(!hears()), SAY_("H10 %s: on while it is up: now", fader)); t_cueoff = 0; CHECK(UNTIL(hears()), SAY_("H10 %s: and off again: it comes back", fader));
    (void)cross;
}
static void by_fader(int v) { moves(HOLD_FADER, (float)v / 1000.f); }
static void by_cross(int v) { static int at; through(at, v); at = v; polls(60); }
/* the deck that sounds and is not in the hands */
static void other_deck(void)
{
    from_zero("mix", "fader"); t_cueoff = 0; to_deck(1); struct hd_rest r = rests(); CHECK(!r.deck && vinyl_l() == -1, "H11 the hands on deck 1, deck 3 is empty: nothing to say, VINYL's light is the player's");
    its_song(); to_deck(3); __atomic_store_n(&t_level[0], 205, __ATOMIC_SEQ_CST); polls(100); r = rests(); CHECK(r.deck == 1 && r.pct == 80 && !r.lies && vinyl_l() == 2, "H11 the hands on deck 3, deck 1 plays at 80 %: that is known; VINYL flashes slowly, the hands are on the second deck of this side");
    moves(HOLD_FADER, 0.f); r = rests(); CHECK(r.deck == 1 && r.pct == 80 && r.lies && vinyl_l() == 2, "H12 as it was found: FADER 1 is down and deck 1 sounds all the same, and that is known");
    __atomic_store_n(&t_level[0], 0, __ATOMIC_SEQ_CST); polls(100); r = rests(); CHECK(!r.deck && vinyl_l() == 2, "H12 deck 1 is not in the room: nothing to say, and VINYL flashes on, for it says one thing only"); __atomic_store_n(&t_level[0], 1, __ATOMIC_SEQ_CST); polls(100); r = rests(); CHECK(r.deck == 1 && r.pct == 1, "H12 a deck that is hardly open: 1 %, never 0");
    __atomic_store_n(&t_level[0], 205, __ATOMIC_SEQ_CST); __atomic_store_n(&t_plays[0], 0, __ATOMIC_SEQ_CST); polls(100); CHECK(!rests().deck, "H12 it stands: nothing sounds"); __atomic_store_n(&t_plays[0], 1, __ATOMIC_SEQ_CST);
    key(RRP_KEY_PLAY, 0); comes_in(); moves(HOLD_FADER, .7f); to_deck(1); r = rests(); CHECK(r.deck == 3 && r.pct > 50 && r.pct < 80 && !r.lies, "H13 the other way round: the hands on deck 1, deck 3 is in the room"); moves(HOLD_FADER, 0.f); r = rests(); CHECK(r.deck == 3 && r.lies && vinyl_l() == -1, "H13 FADER 1 down: deck 3 sounds on; the hands are on deck 1, so VINYL shows its own on and off");
    from_zero("mix", "left"); its_song(); to_deck(3); moves(HOLD_FADER, 0.f); r = rests(); CHECK(r.deck == 1 && !r.lies, "H14 Deck 3 volume on the crossfader: FADER 1 is deck 1's alone and tells the truth");
}
/* MOVE TO MATCH, after the hands changed deck: what stands elsewhere, and where each has to go. As the player does it for its TEMPO slider */
static struct desk seen_desk(void) { polls(60); static struct dc_seen e; dc_seen_get(&e); return e.desk; }
static const char *list(void)                    /* "FADER 1 80 %, (LOW 1 0)": in brackets what is back; ! = a hand moves it and it does nothing */
{
    static char o[200]; struct desk k = seen_desk(); *o = 0;
    for (int i = 0; i < k.set.n; i++) { const struct desk_move *m = &k.set.m[i]; unsigned at = (unsigned)strlen(o); snprintf(o + at, sizeof o - at, m->done ? "%s(%s %s)" : "%s%s %s%s", i ? ", " : "", board_move_name(m->what), m->to, m->stir ? "!" : ""); }
    return k.set.n ? o : "nothing";
}
#define LISTS(t, msg) do { char m_[260]; int ok_ = UNTIL(!strcmp(list(), t)); snprintf(m_, sizeof m_, "%s (%s)", msg, list()); CHECK(ok_, m_); } while (0)
static void slide(float v) { uint8_t b[32] = { 0 }; memcpy(b + RRP_KEY_TEMPO_AT, &v, 4); t_key(RRP_KEY_TEMPO, 1, RRP_OP_ANALOG, b); }
static void to_edit_all(void)
{
    from_zero("mix", "fader"); t_cueoff = 0; to_deck(3); LISTS("nothing", "H15 the hands on 3, no song on it: no list"); its_song();
    LISTS("FADER DOWN, TRIM 0", "H15 a song: FADER 1 stands at 100 %, deck 3 begins silent; TRIM 1 stands at deck 1's -24"); struct desk k = seen_desk();
    CHECK(k.d[0].trim.there && k.d[0].trim.now == 380, "H15 the picture knows what TRIM deck 1 keeps");
    moves(HOLD_FADER, 0.f); LISTS("(FADER DOWN), TRIM 0", "H15 it is down: dim, in its place"); moves(HOLD_TRIM, .5f); LISTS("nothing", "H15 the last one is back: no list"); moves(HOLD_FADER, .6f); moves(HOLD_LOW, .3f); LISTS("nothing", "H15 from there on everything follows the hand"); k = seen_desk();
    CHECK(!k.d[0].fader.pick && !k.d[0].trim.pick && k.d[0].trim.now == 380, "H16 deck 1, not in hand: its picture shows what it has and no second mark");
    slide(0.f); slide(.1f); LISTS("nothing", "H16 the TEMPO slider moves deck 3 from where it is: nothing to edit"); to_deck(1); char want[160]; k = seen_desk(); const char *tempo = k.set.n ? k.set.m[k.set.n - 1].to : "";
    CHECK(k.tempo.pick == 1 && k.set.n == 4 && k.set.m[3].what == DM_TEMPO, "H17 deck 1's TEMPO slider was moved for deck 3: it waits, too"); snprintf(want, sizeof want, "FADER 100 %%, LOW 0, TRIM -24, TEMPO %s", tempo); LISTS(want, "H17 back on deck 1: what it had, the fader first");
    moves(HOLD_LOW, .5f); snprintf(want, sizeof want, "FADER 100 %%, (LOW 0), TRIM -24, TEMPO %s", tempo); LISTS(want, "H17 LOW 1 is back, the others stay where they are"); slide(0.f); moves(HOLD_TRIM, .38f); snprintf(want, sizeof want, "FADER 100 %%, (LOW 0), (TRIM -24), (TEMPO %s)", tempo); LISTS(want, "H17 the slider and TRIM 1 are back");
    moves(HOLD_FADER, .7f); k = seen_desk(); CHECK(k.set.m[0].what == DM_FADER && k.set.m[0].stir && !k.care, "H18 FADER 1 moves and does nothing: its box stands out"); moves(HOLD_FADER, 1.f); LISTS("nothing", "H18 met: nothing left");
    from_zero("mix", "left"); moves(HOLD_TRIM, .5f); cross(700); its_song(); to_deck(3); k = seen_desk(); CHECK(k.set.n && k.set.m[0].what == DM_CROSS && !k.set.m[0].up && !strcmp(k.set.m[0].to, "LEFT"), "H19 Deck 3 volume = CROSSFADER LEFT: first to its silent end");
    through(700, 300); k = seen_desk(); CHECK(k.set.m[0].what == DM_CROSS && k.set.m[0].stir, "H19 moved, and it does nothing yet: it stands out"); through(300, 0); k = seen_desk(); CHECK(!k.set.n || (k.set.m[0].what == DM_CROSS && k.set.m[0].done), "H19 at the end: it works");
}
static void heard(void) { if (!getenv("DCRUN_LIST")) lights_of_3(); else { to_edit_all(); return; } cue_at_full("fader", by_fader); cue_at_full("left", by_cross); other_deck(); to_edit_all(); t_cueoff = 0; set("off"); is_down(6000); set_fader("left"); cross(500); }
