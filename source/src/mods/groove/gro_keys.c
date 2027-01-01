/* gro_keys.c -- ExtendRR: the groovebox: its keys. See gro_mod.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * SLIP LOOP held for half a second opens it (BEAT JUMP if the sample pad has SLIP LOOP). The press waits here: let go sooner, the
 * press and its release go to everybody at that moment, as with the sample pad (samples.c). Held again it hides the panel. While it is open:
 *   deck 1's pads   HATS, CLAP, PERC, KICK in or out with the next bar; with SHIFT one hit on the next 16th
 *   deck 2's pads   the chords on 1, 4, 5, 6 of the key on the next 16th, again and again while held; with SHIFT an octave up
 *   the knob        TURN changes the marked field, PUSH goes to the next one. OUT waits for a PUSH. TURN while a chord pad is held:
 *                   another chord of the key for this pad. OUT at STOP, PUSH: it goes out with the next beat
 *   BACK            hides the panel: one thin line, the knob is free and it plays on. SHIFT + BACK never stops music either, so it does the same;
 *                   with nothing in, and in the demo, it puts the groovebox away
 *   TRACK MARK      hides the panel and brings it back. That is the key of all our panels: platform/panels.c listens to it
 *   a pad mode key  gives that deck its own pads back; the groove plays on
 * Both SHIFT keys (all mods off), a computer, RR Arcade and the demo end it at once. Nothing else is looked at.
 */
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "../../ask/menu.h"
#include "gro_mod.h"
#include "groove.h"
#include "../../ask/busy.h"

#define HOLD_MS 500
struct gro_dj gro_dj = { .energy = 2, .volume = 50, .key = -1, .synth = GRO_AUTO, .follow = GRO_FOLLOW_DRUMS };
XRR_MAY_LACK(xrr_samples_pads);            /* samples/samples.h */
static int g_usable;
enum { IDLE, ARMED, OPENED };
static struct { int st; long at; } g_arm[2];

int xrr_groove_pads(int d) { return GRO_GET(gro_dj.pads[d]); }
static int lent(void) { return xrr_cdjview_lent && xrr_cdjview_lent(); }
static void changed(void) { __atomic_add_fetch(&gro_dj.turn, 1, __ATOMIC_SEQ_CST); }

/* ---- comes and goes ---- */
void gro_open(int d)
{
    if (!GRO_GET(gro_dj.runs)) {                              /* every time from the same place: nothing plays, only the headphones */
        GRO_SET(gro_dj.parts, 0); GRO_SET(gro_dj.room, 0); GRO_SET(gro_dj.pick, 0); GRO_SET(gro_dj.hits, 0); GRO_SET(gro_dj.stabs, 0);
        GRO_SET(gro_dj.field, GRO_F_VOLUME); GRO_SET(gro_dj.volume, 50);
        if (d < 0) xrr_log("GROOVE on, by itself or another key: headphones, 50 %%"); else xrr_log("GROOVE on, deck %d's button held: headphones, 50 %%", d + 1);
    }
    GRO_SET(gro_dj.held, 0); GRO_SET(gro_dj.leave, 0);
    if (d >= 0 && xrr_panel_from) xrr_panel_from(d);
    for (int i = 0; i < 2; i++) GRO_SET(gro_dj.pads[i], !(xrr_samples_pads && xrr_samples_pads(i)));      /* the sample pad's stay its own */
    GRO_SET(gro_dj.panel, 1); GRO_SET(gro_dj.runs, 1); gro_unsay();
    changed();
}
static void hands_off(void) { GRO_SET(gro_dj.pads[0], 0); GRO_SET(gro_dj.pads[1], 0); GRO_SET(gro_dj.held, 0); GRO_SET(gro_dj.panel, 0); changed(); }
void gro_close(const char *why)
{
    hands_off();
    if (!__atomic_exchange_n(&gro_dj.runs, 0, __ATOMIC_SEQ_CST)) return;
    GRO_SET(gro_dj.parts, 0); GRO_SET(gro_dj.room, 0); GRO_SET(gro_dj.pick, 0); GRO_SET(gro_dj.leave, 0);
    xrr_log("GROOVE off (%s)", why);
}

/* ---- the panel hides and comes back, what plays goes on (platform/panel.h) ---- */
static int up(void) { return !GRO_GET(gro_dj.runs) || GRO_GET(gro_dj.leave) ? -1 : GRO_GET(gro_dj.panel) && !xrr_page_open(); }
static void hide(void) { if (GRO_GET(gro_dj.panel)) { GRO_SET(gro_dj.panel, 0); changed(); } }
static void leave(const char *how) { GRO_SET(gro_dj.leave, 1); hands_off(); xrr_log("GROOVE goes out: %s", how); }        /* the drums with the next beat, then the echo */
static int sounds(void) { struct gro_now o; gro_out_now(&o); return GRO_GET(gro_dj.parts) || GRO_GET(gro_dj.held) || o.live || (o.runs && o.chord); }
static void show(void)                    /* the pads stay whose they are: SLIP LOOP held is what takes them */
{
    if (up() < 0) { if (GRO_GET(g_usable) && !lent()) gro_open(-1); return; }
    GRO_SET(gro_dj.panel, 1); changed();
}
void gro_panel_add(void)
{
    static const struct xrr_panel P = { XRR_PANEL_GROOVE, up, hide, show };
    if (xrr_panel_add && xrr_panel_add(&P)) xrr_log("GROOVE no place among the panels: BACK hides, SLIP LOOP held brings it back");
}
/* ---- the fields ---- */
static int within(int x, int least, int most) { return x < least ? least : x > most ? most : x; }
void gro_key_choose(int by) { GRO_SET(gro_dj.key, within(GRO_GET(gro_dj.key) + by, -1, GRO_KEYS - 1)); }
static void turn(int by)
{
    unsigned pads = GRO_GET(gro_dj.held), which = GRO_GET(gro_dj.which); int key = gro_key_now();
    by = within(by, -4, 4); pads = (pads | pads >> GRO_CHORDS) & 15;
    if (pads) { if (key >= 0) GRO_SET(gro_dj.which, gro_cset_pad(which, key, __builtin_ctz(pads), by > 0 ? 1 : -1)); return; }
    switch (GRO_GET(gro_dj.field)) {
    case GRO_F_VOLUME: GRO_SET(gro_dj.volume, within(GRO_GET(gro_dj.volume) + 5 * by, 0, 100)); break;
    case GRO_F_ENERGY: GRO_SET(gro_dj.energy, within(GRO_GET(gro_dj.energy) + by, 1, 4)); break;
    case GRO_F_RHYTHM: GRO_SET(gro_dj.rhythm, within(GRO_GET(gro_dj.rhythm) + by, 0, GRO_RHYTHMS - 1)); break;
    case GRO_F_KIT:    GRO_SET(gro_dj.kit, within(GRO_GET(gro_dj.kit) + by, 0, GRO_KITS - 1)); break;
    case GRO_F_SYNTH:  GRO_SET(gro_dj.synth, within(GRO_GET(gro_dj.synth) + by, GRO_AUTO, GRO_SYNTHS - 1)); break;
    case GRO_F_CHORDS: GRO_SET(gro_dj.which, gro_cset_turn(which, by)); break;
    case GRO_F_KEY:    gro_key_choose(by); break;
    case GRO_F_SONG:   GRO_SET(gro_dj.follow, within(GRO_GET(gro_dj.follow) + by, 0, GRO_FOLLOWS - 1)); break;
    case GRO_F_BEAT:   GRO_SET(gro_dj.beat, within(GRO_GET(gro_dj.beat) + (by > 0 ? 1 : -1), 0, GRO_BEATS - 1)); xrr_log("GROOVE beat of: %s", (const char *const[]){ "MASTER", "DECK 1", "DECK 2" }[GRO_GET(gro_dj.beat)]); break;
    default:           GRO_SET(gro_dj.pick, within(GRO_GET(gro_dj.pick) + (by > 0 ? 1 : -1), GRO_STOP, GRO_FADER)); break;      /* nothing changes before the PUSH */
    }
}
static void push(void)
{
    int f = GRO_GET(gro_dj.field), pick = GRO_GET(gro_dj.pick);
    if (f == GRO_F_OUT && pick == GRO_STOP) { leave("STOP"); return; }
    if (f == GRO_F_OUT && pick == GRO_FADER && GRO_GET(gro_dj.room) < GRO_FADER) {
        int d = gro_free_now();
        if (d < 0) { gro_say("NO FREE FADER: STOP ONE DECK", 5000); return; }
        GRO_SET(gro_dj.room, GRO_FADER + d); xrr_log("GROOVE out: deck %d's fader", d + 1); return;
    }
    if (f == GRO_F_OUT && pick < GRO_FADER && pick != GRO_GET(gro_dj.room)) { GRO_SET(gro_dj.room, pick); xrr_log("GROOVE out: %s", pick ? "THE ROOM, over the next bar" : "headphones"); return; }
    GRO_SET(gro_dj.field, (f + 1) % GRO_FIELDS);
}

/* ---- the key thread ---- */
static int pad_key(int d, int n, unsigned op, int shifted)
{
    static volatile int own[2][4]; static unsigned bit[4]; int down = op == RRP_OP_DOWN;
    if (!rrp_press(&own[d][n], op, down && xrr_groove_pads(d) && !lent())) return 0;
    if (d == 0) {
        if (down && shifted) __atomic_fetch_or(&gro_dj.hits, 1u << n, __ATOMIC_SEQ_CST);
        else if (down) __atomic_fetch_xor(&gro_dj.parts, 1 << n, __ATOMIC_SEQ_CST);
    } else if (down) {
        bit[n] = 1u << (n + (shifted ? GRO_CHORDS : 0));
        __atomic_fetch_or(&gro_dj.stabs, bit[n], __ATOMIC_SEQ_CST); __atomic_fetch_or(&gro_dj.held, bit[n], __ATOMIC_SEQ_CST);
    } else if (op == RRP_OP_UP || op == RRP_OP_CANCEL) __atomic_fetch_and(&gro_dj.held, ~bit[n], __ATOMIC_SEQ_CST);
    if (down) changed();
    return 1;
}
/* The deck is in this button's mode under ours: to the player the press would be one for the other page (as in samples.c) */
static int same_mode(int d, unsigned id)
{
    static const unsigned OF[] = { RRP_KEY_HOTCUE, RRP_KEY_HOTCUE, RRP_KEY_BEATLOOP, RRP_KEY_SLIPLOOP, RRP_KEY_BEATJUMP };
    uint32_t pl = 0, inn = 0, mode = 0; int stems = 0, bypass; unsigned muted;
    if (rrp_deck_innards(d, &pl, &inn) || rrp_peek_word(inn + PI_PADMODE, &mode) || mode > 4) return 0;
    sct_state(d, &stems, &muted, &bypass);
    return !stems && OF[mode] == id;
}
static unsigned opener(void) { char v[16]; return xrr_cfg_on("sample_pad", 0) && xrr_cfg("sample_key", v, sizeof v) && !strcmp(v, "slip loop") ? RRP_KEY_BEATJUMP : RRP_KEY_SLIPLOOP; }
const char *gro_opener(void) { return opener() == RRP_KEY_BEATJUMP ? "BEAT JUMP" : "SLIP LOOP"; }
static void give_back(int d)
{
    if (!__atomic_exchange_n(&gro_dj.pads[d], 0, __ATOMIC_SEQ_CST)) return;
    if (d == 1) GRO_SET(gro_dj.held, 0);
    changed(); xrr_log("GROOVE deck %d: the pads are the player's again", d + 1);
}
static int mode_key(int d, unsigned id, unsigned op)
{
    static int own[2][4];                                     /* 1 = this press is over, 2 = it may become a hold; 4: and it does only that */
    int *o = &own[d][id - RRP_KEY_HOTCUE], was = *o, armed = ARMED;
    if (op == RRP_OP_DOWN) {
        int same = xrr_groove_pads(d) && same_mode(d, id);
        *o = 0;
        if (id == opener() && GRO_GET(g_usable) && !lent() && !(xrr_samples_pads && xrr_samples_pads(d))) { *o = same ? 6 : 2; GRO_SET(g_arm[d].at, xrr_now_ms()); GRO_SET(g_arm[d].st, ARMED); }
        else { *o = same; give_back(d); }
        return *o != 0;
    }
    if (!was || (op != RRP_OP_UP && op != RRP_OP_CANCEL)) return was != 0;
    *o = 0;
    if (!(was & 2)) return 1;
    int brief = __atomic_compare_exchange_n(&g_arm[d].st, &armed, IDLE, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    if (!brief) { GRO_SET(g_arm[d].st, IDLE); return 1; }
    give_back(d);
    return was & 4 ? 1 : XRR_KEY_TAP;                          /* a short one: everybody gets it now */
}
static long g_backed = -1000;                                  /* when BACK was ours; the views may be asked before or after us */
int xrr_groove_back(void) { return xrr_now_ms() - GRO_GET(g_backed) < 50 || (GRO_GET(gro_dj.runs) && GRO_GET(gro_dj.panel) && gro_panel_mine()); }
static int groove_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], back, knob, ends[2]; int runs = GRO_GET(gro_dj.runs);
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    int shifted = shift[1] || shift[2], mine = runs && GRO_GET(gro_dj.panel) && !xrr_page_open() && gro_panel_mine() && !lent();
    if (id == RRP_KEY_BACK) {
        int take = op == RRP_OP_DOWN && mine;
        if (take) { GRO_SET(g_backed, xrr_now_ms()); if (shifted && (gro_demo_on() || !sounds())) leave("SHIFT + BACK"); else hide(); }
        return rrp_press(&back, op, take);
    }
    if (id == RRP_KEY_KNOB) {
        if (op == RRP_OP_TURN) { if (!mine || shifted) return 0; turn(*(const int32_t *)(b + 12)); changed(); return 1; }
        int take = op == RRP_OP_DOWN && mine && !shifted;
        if (take) { push(); changed(); }
        return rrp_press(&knob, op, take);
    }
    if (ch < 1 || ch > 2) return 0;
    if (id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4) return pad_key((int)ch - 1, (int)(id - RRP_KEY_PAD1), op, shifted);
    if (id == opener()) {                                      /* with SHIFT: out with it, from every screen, as SHIFT + HOT CUE ends the caught loops */
        int take = op == RRP_OP_DOWN && shifted && runs && !lent();
        if (take && !GRO_GET(gro_dj.leave)) { leave("SHIFT + its button"); changed(); }
        if (rrp_press(&ends[ch - 1], op, take)) return 1;
    }
    return id >= RRP_KEY_HOTCUE && id <= RRP_KEY_SLIPLOOP ? mode_key((int)ch - 1, id, op) : 0;
}
int gro_keys_in(void) { return xrr_onkey_install() || xrr_onkey_claim(groove_key) ? -1 : 0; }

/* ---- own thread: the half second ---- */
/* The button that opens it hides it as well. But it gives back pads that were given away, and it ends the demo */
static void held(int d)
{
    int ours = 1;
    for (int i = 0; i < 2; i++) ours &= xrr_groove_pads(i) || (xrr_samples_pads && xrr_samples_pads(i));
    if (up() == 1 && ours && !gro_demo_on()) hide(); else gro_open(d);
}
void gro_keys_hold(int usable)
{
    GRO_SET(g_usable, usable);
    for (int d = 0; d < 2; d++) {
        int armed = ARMED;
        if (GRO_GET(g_arm[d].st) != ARMED || xrr_now_ms() - GRO_GET(g_arm[d].at) < HOLD_MS || !usable) continue;
        if (__atomic_compare_exchange_n(&g_arm[d].st, &armed, OPENED, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) held(d);
    }
}
