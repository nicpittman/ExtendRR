/* host_dcrun_page.h -- ExtendRR: the mixer of decks 3 and 4 while something else has the screen. Included by host_dcrun_test.c.
 *
 * From the log of test15 on the player: DECK 1/2 was held while a test had its box over the screen, so the mixer was open and nobody saw it.
 * Half a minute later two PUSHes, meant for that box, put deck 3 into the mix; and CDJ View stood still all that time, for the page that was
 * not there "lay over it".
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static int push_key(void) { uint8_t b[32] = { 0 }; int mine = t_key(RRP_KEY_KNOB, 0, RRP_OP_DOWN, b); t_key(RRP_KEY_KNOB, 0, RRP_OP_UP, b); return mine; }
static int way_is(const char *v) { char s[16] = ""; polls(120); xrr_cfg("deckc", s, sizeof s); return !strcmp(s, v); }
static void hidden_page(void)
{
    static struct cdjv_state s; static struct cdjv_canvas c; int mine;
    s.layout = CDJV_STACKED; s.show = 1; t_view = 1; set("off"); is_down(4000); set("mix"); set_fader("left"); polls(900); song_on_3();
    /* a box is up: the mixer does not come */
    t_over = 1; polls(100); deck_held(); CHECK(!DS.mixer && !DS.page && xrr_deck3_draw(&s, &c) == 3, "G62 DECK 1/2 held under a test's box: no mixer behind it, and CDJ View goes on"); if (DS.mixer) deck_held();
    /* it is there and a box comes over it */
    t_over = 0; polls(100); deck_held(); WANT(t_note && t_note->h == mixer_h(3) && DS.page == DC_PAGE_MIXER, "G62 the box is gone, held again: the mixer");
    t_over = 1; polls(120); CHECK(!DS.page && xrr_deck3_draw(&s, &c) == 3, "G62 a box over it: CDJ View draws again at once");
    mine = push_key(); mine |= push_key(); CHECK(!mine && way_is("mix"), "G62 PUSH twice: the box's, deck 3 stays where it is"); mine = t_key(RRP_KEY_BACK, 0, RRP_OP_DOWN, (uint8_t[32]){ 0 }); t_key(RRP_KEY_BACK, 0, RRP_OP_UP, (uint8_t[32]){ 0 }); CHECK(!mine, "G62 and so is BACK");
    later(4000); polls(200); t_over = 0; polls(300); CHECK(!DS.mixer && !DS.page && !t_note, "G62 a few seconds unseen: it is closed, and does not come back by itself");
    /* a mixer that is seen: PUSH does nothing, and what lies behind it does not get it */
    deck_held(); UNTIL(DS.page == DC_PAGE_MIXER); later(1000); polls(100); mine = push_key(); mine &= push_key(); CHECK(mine && way_is("mix") && DS.page == DC_PAGE_MIXER, "G62 PUSH in the mixer: it stays, the extra deck stays in the mix, and nothing behind it gets the key");
    key(RRP_KEY_BACK, 0); WANT(!t_note && !DS.mixer, "G62 BACK closes it"); t_view = 0; set("off"); is_down(4000);
}
