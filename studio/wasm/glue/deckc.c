/* What Studio's drawing of the player says about Deck 3's controls (menu-host.js DECK3_FIELDS). */
int sim_deck3_loud(int x);                       /* deck3_host.c */
/* The fader of deck d's side: 0 it works, 1 up and 2 down to the extra deck's place, 5 all the way down first, 3 up and 4 down to deck 1's or 2's */
static int fader_waits(struct deckc *d)
{
    if (d->in.strip && lh_waits(&d->st, LH_FADER)) return d->st.c[LH_FADER].val <= LH_DOWN ? 5 : lh_up(&d->st.c[LH_FADER]) ? 1 : 2;
    return d->in.wait1 >> LH_FADER & 1 ? d->back[LH_FADER].now > d->back[LH_FADER].real ? 3 : 4 : 0;
}
EXPORT(studio_deck3) int studio_deck3(int what)
{
    int mode = dc_mode_now(), song = D.x.state > XD_EMPTY;
    if (what >= 16) switch (what) {
    case 16: return xrr_deckc_shows();           /* the visible layout, not the hidden-ready engine's count */
    case 17: return sim_deck3_loud(0);
    case 18: return sim_deck3_loud(1);
    case 19: {
        struct xd_info info;
        return xd_get(0, &info) ? 0 : (int)info.id;
    }
    default: return 0;
    }
    if (mode == DC_OFF) return 0;
    switch (what) {
    case 0: return mode;
    case 1: return D.side == DC_SIDE;
    case 2: return song;
    case 3: return D.x.state == XD_PLAYING;
    case 4: if (D.in.one) return mode != DC_MIX || !D.in.strip ? 0 : lh_waits(&D.st, LH_FADER) ? 1 : 2;
        return mode != DC_MIX || D.in.xf == DC_XF_NOT_THRU ? 0 : D.in.xf == DC_XF_LOCKED ? 1 : 2;
    case 5: return song && D.picks >= 0;
    case 6: return DS.page;
    case 7: return D.in.right;
    case 9: return D.in.one;
    case 11: return D.in.knob;
    /* Deck 4, with 4 DECKS: 0 = not there, 1 empty, 2 a song, 3 plays; its side has the hands; its volume in percent; 3 or 4 under the hands of side 1 and 2 */
    case 12: return DS.ours < 2 ? 0 : dc_decks[1].x.state == XD_PLAYING ? 3 : dc_decks[1].x.state > XD_EMPTY ? 2 : 1;
    case 13: return DS.ours > 1 && dc_decks[1].side == 1;
    case 14: return DS.ours > 1 ? sim_deck3_loud(1) : 0;
    case 10: return fader_waits(&dc_decks[0]);
    case 15: return DS.ours > 1 && dc_decks[1].in.one ? fader_waits(&dc_decks[1]) : 0;
    case 8: { int32_t at; return song && xd_where(0, &at) ? (int)((int64_t)at * 10 / 441) : 0; }
    }
    return 0;
}
