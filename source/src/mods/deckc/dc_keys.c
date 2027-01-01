/* dc_keys.c -- ExtendRR, deck C: the player's keys, and which song SHIFT + LOAD means. The rule is in dc_core.c.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Before all other mods (xrr_onkey_claim): what deck C takes, neither they nor the player see. A press that was the player's stays
 * the player's until it is let go, and the other way round.
 * The song: with our own list open the menu's thread asks us (menu.c, LOAD with SHIFT). In the player's list SHIFT + LOAD looks
 * twice at the row under the cursor, as SHIFT + TAG TRACK does for UP NEXT (browse/upnext_stock.c), and answers a moment later.
 */
#include "deckc_int.h"
#include "../decks/xd_look.h"
#include "../../platform/computer.h"
#include "../../platform/input.h"
#include "../../platform/panel.h"
#include "../../platform/stockui.h"
#include "../stems/stemctl.h"
#include "../../ask/listen.h"
#include "../../ask/busy.h"
XRR_MAY_LACK(xrr_listen_waits);         /* ask/listen.h */

static volatile long g_backed;

/* Stems' worker reads these through dc_sign.h, off the sound thread. */
int xrr_deckc_cue(int x, int32_t *frame)
{
    if (x < 0 || x >= DC_OURS || !frame) return 0;
    dc_lock(x); int32_t at = D.cue; int have = D.in.x >= DC_X_STANDS; dc_unlock();
    if (!have || at < 0) return 0;
    *frame = at; return 1;
}
int xrr_deckc_padmode(int x) { if (x < 0 || x >= DC_OURS) return -1; dc_lock(x); int m = D.h.pads.mode; dc_unlock(); return m; }

/* SHIFT + BACK is deck C's now, or was a moment ago: CDJ View stays then */
int xrr_deckc_back(void) { return dc_mode_now() != DC_OFF && (D3.side >= 0 || dc_decks[1].side >= 0 || xrr_now_ms() - g_backed < 50); }

static void say(int x, int why) { dc_lock(x); D.in.ms = xrr_now_ms(); D.key_at = D.in.ms; dc_say_why(&D.h, &D.in, why, 0); dc_unlock(); }
/* 4 decks are chosen, and this side's is not there: why. The song does not go to deck 3 instead */
static const char *no_deck(int side) { return !DS.four || side != 1 || DS.ours > 1 ? NULL : DS.no_four; }
static int to_deck(int side) { return DS.four && side == 1 ? 1 : dc_of_side(side); }          /* which of ours gets the song, also while deck 4 is still on its way */
/* -> NULL = it comes, else what the list says. x: which of ours; side: whose LOAD it was */
static const char *load(int x, int side, int kind, uint32_t id)
{
    const char *const no4 = no_deck(side); if (no4) { DS.no_four_at = xrr_now_ms(); return no4; }
    static struct dc_song s;             /* the menu's thread alone */
    static char t[52]; struct dc_words w; struct dc_more no = { 0 }; int before;
    if (dc_song_find(kind, id, &s)) { say(dc_of_side(side), DC_W_NO_LIB); return "NOT IN THE LIBRARY"; }
    if (!DS.measured || x >= DS.ours) {          /* switched on this very second: the song waits for its deck, and the screens say LOADING */
        if (dk_wish(&s, x)) return NULL;
        say(dc_of_side(side), DC_W_UNSURE); return "TRY AGAIN";
    }
    dc_lock(x);
    D.in.ms = D.key_at = xrr_now_ms(); before = D.h.n; D.pick = s;
    dc_press(&D.h, &D.in, DC_K_LOAD, side, 1); D.side = D.h.side;
    int ok = D.h.n > before;
    dc_words(&D.h, &D.in, &no, &w); snprintf(t, sizeof t, "%s", w.say);
    dc_unlock();
    if (!ok) xrr_log("DECKC not loaded: %s", t);
    return ok ? NULL : t;
}
#define ONLY_THREE "ON DECK 3. DECK 4 IS OFF (NUMBER OF DECKS)"          /* SHIFT + LOAD 2 with 3 decks: the song goes to the only extra deck, and it says so */
void xrr_deckc_list_load(int side)       /* our own list, the menu's thread */
{
    int kind = 0; uint32_t id = 0;
    if (!xrr_brw_pick || !xrr_brw_note) return;
    if (!xrr_brw_pick(&kind, &id)) { xrr_brw_note(0, "CHOOSE A SONG FIRST"); return; }
    dk_asked();
    if (dc_mode_now() == DC_OFF) {               /* the song switches them on, no menu */
        static struct dc_song s; const char *no = dc_song_find(kind, id, &s) ? "NOT IN THE LIBRARY" : dc_wake(&s, side);
        if (no) xrr_log("DECKC not switched on by SHIFT + LOAD: %s", no);
        xrr_brw_note(!no, no ? no
                     : side && xrr_deckc_offers() > 3 ? "DECK 4 LOADS. TO HEAR IT: FADER DOWN, THEN UP" : side ? ONLY_THREE : "DECK 3 LOADS. TO HEAR IT: FADER DOWN, THEN UP");
        return;
    }
    const int x = to_deck(side); const char *no = load(x, side, kind, id);
    xrr_brw_note(!no, no ? no : x ? "ON DECK 4: THE RIGHT SIDE" : side && xrr_deckc_four_why() ? ONLY_THREE : "ON DECK " DC_NAME ": THE LEFT SIDE");
}
/* The player's list answers later and from another thread, so each LOAD has an answer of its own: with one for both, two quick ones could change decks */
static void from_list(int side, int kind, uint32_t id)
{
    if (!xrr_mods_on()) return;                  /* the answer may arrive after All mods OFF: it is no longer our request */
    if (!id) { say(dc_of_side(side), DC_W_UNSURE); return; }
    if (kind < 0) { say(dc_of_side(side), DC_W_NO_LIB); return; }
    if (dc_mode_now() != DC_OFF) { load(to_deck(side), DS.four ? side : 0, kind, id); return; }
    static struct dc_song s;
    if (dc_song_find(kind, id, &s)) { say(dc_of_side(side), DC_W_NO_LIB); return; }
    const char *no = dc_wake(&s, side);
    if (no) say(dc_of_side(side), DC_W_UNSURE);
}
static void from_left(int kind, uint32_t id) { from_list(0, kind, id); }
static void from_right(int kind, uint32_t id) { from_list(1, kind, id); }

static int key_of(unsigned id)
{
    switch (id) {
    case RRP_KEY_PLAY: return DC_K_PLAY;
    case RRP_KEY_CUE: return DC_K_CUE;
    case RRP_KEY_VINYL: return DC_K_VINYL;
    case RRP_KEY_MASTERTEMPO: return DC_K_MT;
    case RRP_KEY_MASTER: return DC_K_MASTER;
    case RRP_KEY_TEMPORANGE: return DC_K_RANGE;
    case RRP_KEY_JOGTOUCH: return DC_K_TOUCH;
    case RRP_KEY_LOAD: return DC_K_LOAD;
    case RRP_KEY_SYNC: return DC_K_SYNC;
    case RRP_KEY_DECKSELECT: return DC_K_DECK;
    case RRP_KEY_BACK: return DC_K_BACK;
    case RRP_KEY_HPCUE: return DC_K_HPCUE;
    case RRP_KEY_HOTCUE: return DC_K_HOTCUE;
    case RRP_KEY_BEATLOOP: return DC_K_BEATLOOP;
    case RRP_KEY_BEATJUMP: return DC_K_BEATJUMP;
    case RRP_KEY_SLIPLOOP: return DC_K_SLIPLOOP;
    case RRP_KEY_LOOPIN: return DC_K_LOOPIN;
    case RRP_KEY_LOOPOUT: return DC_K_LOOPOUT;
    case RRP_KEY_RELOOP: return DC_K_RELOOP;
    case RRP_KEY_CALLPREV: return DC_K_CALLPREV;
    case RRP_KEY_CALLNEXT: return DC_K_CALLNEXT;
    case RRP_KEY_PAD1: case RRP_KEY_PAD1 + 1: case RRP_KEY_PAD1 + 2: case RRP_KEY_PAD4: return DC_K_PAD + (int)(id - RRP_KEY_PAD1);
    case RRP_KEY_TRACKFWD: return DC_K_NEXT;             /* the only two of a side with a number among the screen's keys */
    case RRP_KEY_TRACKREV: return DC_K_BEGIN;
    case RRP_KEY_SEARCHFWD: return DC_K_SON;
    case RRP_KEY_SEARCHREV: return DC_K_SBACK;
    default: return (id >> 8 == 0x41 || id >> 8 == 0x43) && id != RRP_KEY_SHIFT ? DC_K_OTHER : -1;            /* the rest of a deck's own keys */
    }
}
static int jog(int s, const uint8_t *b)  /* a step of the wheel */
{
    static int64_t last[2];
    float speed; int64_t now = xd_clock(), dt = now - last[s];
    memcpy(&speed, b + JOG_KEY_SPEED, sizeof speed);
    last[s] = now;
    const int x = dc_of_side(s);
    if (dc_decks[x].side != s) return 0;         /* most steps of a wheel: no lock for them */
    if (!(speed > -40.f && speed < 40.f)) speed = 0;
    if (dt > 40000) dt = 10000;
    dc_lock(x); int mine = D.h.side == s && dc_jog(&D.h, s, dc_turn(speed, dt)); dc_unlock();
    return mine;
}

static int to_side(int deck) { return (deck - 1) & 1; }
static void in_hand(int x) { D.key_at = D.in.ms; if (DS.ours > 1) DS.last = x; }          /* with its lock. Now, not with the next picture: the next press may be quicker */
/* A key comes up; mine: its press was ours. Or the player calls the press off: then nothing comes of it, neither a tap nor what holding it
 * does. What sounds or runs only as long as it is held ends either way */
static void let(int x, int key, int mine, int off)
{
    if (key == DC_K_TOUCH) { if (mine) { dc_lock(x); dc_turn_touch(0); dc_unlock(); } return; }
    if (key != DC_K_LOAD && key != DC_K_DECK && !(mine && (key == DC_K_SYNC || key == DC_K_CUE || key == DC_K_SON || key == DC_K_SBACK || key >= DC_K_PAD))) return;
    dc_lock(x);
    if (key == DC_K_LOAD) D.h.load_at = 0;
    else if (key == DC_K_SYNC) { if (off) D.h.sync_at = 0; else dc_sync_up(&D.h); }
    else if (key == DC_K_CUE) dc_cue_up(&D.h);
    else if (key >= DC_K_PAD) dc_pads_up(&D.h, key - DC_K_PAD);
    else if (key != DC_K_DECK) dc_search_up(&D.h);
    else if (off) D.h.deck_at = 0;
    else { D.in.ms = xrr_now_ms(); if (D.h.deck_at && (DS.ours < 2 || to_side(D.in.to) == x)) in_hand(x); dc_deck_up(&D.h, &D.in); D.side = D.h.side; }
    dc_unlock();
}
static int page_seen(void) { return DS.page && !dc_covered(); }
int xrr_deckc_covers(void) { return page_seen(); }
XRR_MAY_LACK(xrr_samples_pads);       /* ../samples/smp_over.c: that side's pads are the sample pad's, which was opened after us */
/* SHIFT + CUE/LOOP CALL opens the FX page or the Groovebox (menu/callkeys.c), also while the hands are on one of ours. Then the press is kept here,
 * whatever the panel says: the player's deck must not hear it */
XRR_MAY_LACK(xrr_panel_call);
static int call_page(int key)
{
    char v[16];
    if ((key != DC_K_CALLPREV && key != DC_K_CALLNEXT) || (xrr_cfg("call_keys", v, sizeof v) && !strcmp(v, "stock"))) return 0;
    return key == DC_K_CALLPREV ? xrr_cfg_on("fx_page", 1) : xrr_cfg("groove", v, sizeof v) && strcmp(v, "off");
}
static int deckc_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], own[4][0x40][2], back, deck;
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    if (!xrr_mods_on()) return 0;                 /* All mods OFF: the player gets its own first SHIFT + LOAD too */
    if (id == RRP_KEY_KNOB && op != RRP_OP_TURN) { static volatile int push; return rrp_press(&push, op, page_seen()); }      /* on the mixer PUSH does nothing, neither here nor in what is behind it */
    int key = key_of(id), two = ch == 1 || ch == 2, s = (int)ch - 1;
    if (key < 0 || (!two && key != DC_K_BACK && key != DC_K_DECK)) return 0;
    static int waits[2]; const int l = two && xrr_listen_waits ? xrr_listen_waits(&waits[s], id, ch, op, shift[1] || shift[2]) : 0;
    if (l == 1) return 0;              /* in our list, held, it is LISTEN's (../listen); a short press comes when it is let go */
    if (l == 2) op = RRP_OP_DOWN;
    int on = dc_mode_now() != DC_OFF && !(xrr_cdjview_lent && xrr_cdjview_lent());
    if (on && two && ((key >= DC_K_PAD && key < DC_K_PAD + 4) || key == DC_K_HOTCUE || key == DC_K_BEATLOOP || key == DC_K_BEATJUMP || key == DC_K_SLIPLOOP)) {
        const int x = dc_of_side(s);
        if (dc_decks[x].side == s && sct_extra_key && sct_extra_key(x, id, ch, op, shift[1] || shift[2])) return 1;
    }
    if (id == RRP_KEY_JOG) return on && op == RRP_OP_TURN ? jog(s, b) : 0;
    if (id == RRP_KEY_TEMPO) {
        float v; memcpy(&v, b + RRP_KEY_TEMPO_AT, sizeof v);         /* -1 .. 1, up is faster */
        if (op != RRP_OP_ANALOG || !on || !(v >= -1.f && v <= 1.f)) return 0;
        dc_lock(dc_of_side(s)); int mine = dc_slider(&D.h, &D.in, s, (int32_t)(v * 1000.f)); dc_unlock();
        return mine;
    }
    if (op == RRP_OP_DOWN && key >= DC_K_PAD && key < DC_K_PAD + 4 && xrr_samples_pads && xrr_samples_pads(s)) return 0;       /* one press, one part */
    volatile int *mine = key == DC_K_BACK ? &back : key == DC_K_DECK ? &deck : &own[id >> 8 == 0x43 ? 1 : id >> 8 == 0x42 ? 2 : id >> 8 == 0x50 ? 3 : 0][id & 0x3f][s];
    /* SHIFT + SYNC is Automix's, also while the hands are on one of ours: it mixes decks 1 and 2 */
    const int autos = (shift[1] || shift[2]) && key == DC_K_SYNC && xrr_automix_deck && xrr_cfg_on("automix_key", 1);
    int sh = shift[1] || shift[2], menu = xrr_page_open && xrr_page_open(), list = xrr_menu_list_open && xrr_menu_list_open(), take = 0, to_1 = 0;
    if (op == RRP_OP_DOWN && key == DC_K_LOAD && sh && rrp_computer_mode() != 1 && !dc_stock_load()) {
        /* From power-on, also before any menu: SHIFT + LOAD is always a request for an extra deck. It is never
         * allowed to fall through to the player's deck 1 or 2. Our own list takes it itself (menu.c). */
        take = !list;
        dk_asked();
        const int accept = xrr_deckc_ready && xrr_deckc_ready();
        if (on && accept) { dc_lock(dc_of_side(s)); D.in.ms = xrr_now_ms(); dc_load_down(&D.h, &D.in); dc_unlock(); }
        if (menu && take) say(dc_of_side(s), DC_W_MENU);
        else if (take && !accept) say(dc_of_side(s), DC_W_UNSURE);       /* stopped or leaving: no new request for the picker to finish */
        else if (take && (!xrr_upnext_stock_pick || !xrr_upnext_stock_pick(s ? from_right : from_left))) say(dc_of_side(s), DC_W_NO_PICK);
        if (!on) DS.off_at = xrr_now_ms();
    } else if (op == RRP_OP_DOWN && on && !autos && !(menu && (key == DC_K_BACK || key == DC_K_LOAD || (key == DC_K_DECK && !list))) && rrp_computer_mode() != 1) {
        if (sh && two && dc_decks[dc_of_side(s)].side == s && call_page(key)) {
            take = 1; if (xrr_panel_call) xrr_panel_call(key == DC_K_CALLPREV ? XRR_PANEL_FX : XRR_PANEL_GROOVE, s);
        } else if (key == DC_K_BACK && !sh && page_seen()) {            /* the page over the whole screen is left */
            take = 1; if (DS.page == DC_PAGE_MIXER) DS.mixer = 0; else __atomic_store_n(&D3.teach_over, 1, __ATOMIC_SEQ_CST);
        } else {
            const int both = !two && DS.ours > 1;                            /* DECK 1/2 and BACK have no side: with 4 decks both of ours hear them */
            const int to = both && key == DC_K_DECK ? dc_deck_next(xrr_deckc_hand()) : 0;
            for (int x = both ? 0 : two ? dc_of_side(s) : 0, last = both ? 1 : x; x <= last; x++) {
                if (!dc_is_shown(x) && (key == DC_K_VINYL || key == DC_K_DECK)) continue;          /* a side goes to a deck that is on the screens, and to no other */
                dc_lock(x);
                D.in.ms = xrr_now_ms(); D.in.to = (uint8_t)to;
                const int mine = dc_press(&D.h, &D.in, key, two ? s : both ? x : s, sh); take |= mine; D.side = D.h.side;
                if (mine && key == DC_K_TOUCH) dc_turn_touch(1);
                to_1 = mine && key == DC_K_VINYL && !sh && D.side < 0 && D.in.act == 1 && DS.ours < 2;
                if (to ? !mine && to_side(to) == x : mine || D.h.tap_at == D.in.ms) in_hand(x);           /* also a DECK 1/2 that is the player's: the boxes */
                dc_unlock();
            }
            if (take && key == DC_K_BACK) {
                g_backed = xrr_now_ms();
                /* With one of the player's lists or menus up the same press closes that too (menu/home.c): else BACK leaves it there.
                 * Only if it is known to be up: on the decks the press stays here */
                if (sh && (rrp_stock_screen() > (int)UIB_MODE_PLAY || rrp_stock_menu() > 0)) take = 0;
            }
            if (take && key == DC_K_VINYL && !sh && DS.vinyl_both && DS.ours > 1 && dc_is_shown(!dc_of_side(s))) {          /* deckc_vinyl = both sides: the other one goes to the same pair, 1 and 2 or 3 and 4 */
                const int x = dc_of_side(s), to = dc_decks[x].side >= 0;
                dc_lock(!x);
                D.in.ms = xrr_now_ms(); if ((D.h.side >= 0) != to) dc_press(&D.h, &D.in, key, !x, 0);
                D.side = D.h.side;
                dc_unlock();
            }
        }
    }
    if (op == RRP_OP_UP || op == RRP_OP_CANCEL) {
        const int both = !two && DS.ours > 1;
        for (int x = both ? 0 : two ? dc_of_side(s) : 0, last = both ? 1 : x; x <= last; x++) let(x, key, *mine, op == RRP_OP_CANCEL);
    }
    int kept = rrp_press(mine, op, take);
    if (to_1 && kept && !menu && !list && !rrp_stock_elsewhere()) return XRR_KEY_AS(RRP_KEY_DECKSELECT);          /* VINYL: to deck 1, and the player's DECK 1/2 stood on 2. It gets one press of that, and all agree: only on its PLAY screen, in its lists that key does more */
    return l == 2 ? take : kept;
}
int dc_keys_in(void)
{
    static int in;
    if (!in) in = xrr_onkey_install() || xrr_onkey_claim(deckc_key) ? -1 : 1;
    return in == 1 ? 0 : -1;
}
