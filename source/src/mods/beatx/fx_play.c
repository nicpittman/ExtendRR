/* fx_play.c -- ExtendRR: the FX page. An effect is chosen on it, and the player's own Beat FX controls play it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * SHIFT + a COLOR FX button opens it, or both BEAT keys held; the same again closes it, and BACK. 12 effects, those of a Pioneer mixer's Beat FX: the player's 8 stay the
 * player's, the page only sets its type (rrfx). REV ROLL is beatx.c's. The others are fx_list.c's: for those the player stands on TRANS,
 * which has the lengths they need and keeps no sound of its own. beatx.c lets the song through in place of it and the effect works on
 * what the player made of the block. So LEVEL/DEPTH, BEAT and the channel switch are the player's in every case, and nothing new is patched for it.
 *
 * PUSH switches one on, just that one; PUSH on it again switches it off. With SHIFT, or with fx_tap = stack, it joins the one that is on where
 * the two can play together (fx_join). A Color FX (fx_on.h) goes beside them always: up to three. Where it can not, the one it can not live with goes, and the page says which and why.
 * The pair is the chain OWN (fx_chain.h), whether its row is on the page or not. FX ON/OFF is the player's: it switches off both Beat FX,
 * and a Color FX that was switched on here goes with the same press. One switched on with its own button is the DJ's and stays.
 *
 * SHIFT + FX ON/OFF while it is ON ends the effect the way the page says: CUT, ECHO OUT, BACKSPIN. BEAT < > goes through the
 * choices of an effect that has some; they stand at the bottom of the page too, for the knob. MANUAL of TRANS GATE: BROWSE sets the
 * speed while it plays, with the page open once MANUAL was pushed, until PUSH.
 *
 * With fx_chains = on the page has one more row: two effects one after the other (fx_chain.h), five made up and one put together here.
 * One that begins with the player's own effect leaves the player on that one, and ours works on what it made.
 *
 * As delivered (fx_page_size = all effects) both decks stay above it, and the effects are tiles as the 8 pads lie, a row for each bank, all in
 * sight, the COLOR FX too (fx_all.c, fx_bank.c). WITH DECKS shows one bank at a time, larger (fx_deck.c). The pads play them while the page is open (fx_pads.c): a press and the effect is on at once. What a tap, two pads together and a
 * held pad mean is in fx_taps.h. While a pad is held TURN is how much of that one, and BEAT < > its own. A pad on CUT, ECHO OUT or BACKSPIN ends what is on that way now;
 * where there is nothing for CUT or ECHO OUT to end, the foot of the page says so.
 * Over the whole screen (full screen) the rows are those of fx_full.c, with the COLOR FX buttons and ALL OFF on them too. The small page
 * lies over the half of the deck that does not play, where the decks are one above the other.
 *
 * Settings: fx_page = on (default) / off. fx_page_size = all effects (default) / with decks / small / full screen. fx_pads = on (default) / off. fx_tap = one effect (default) / stack. fx_chains = on / off (default). fx_more = on (default) / off: seven more, for which the player
 * or a Pioneer mixer has another one, or none.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/display.h"
#include "../../platform/panel.h"
#include "../../platform/input.h"
#include "../../platform/meminfo.h"
#include "../../platform/peek.h"
#include "../../platform/stockui.h"
#include "../../ask/view.h"
#include "../colorfx/colorfx.h"
#include "../fxtime/fxtime.h"
#include "../param/param.h"
#include "../../ask/menu.h"
#include "../../ask/busy.h"
#include "../rrfx/rrfx.h"
#include "beatx.h"
#include "fx_beat.h"
#include "fx_btn.h"
#include "fx_chain.h"
#include "fx_dry.h"
#include "fx_on.h"
#include "fx_draw.h"
#include "fx_loop.h"
#include "fx_pads.h"
#include "fx_snap.h"
#include "fx_taps.h"
#include "../../ask/warn.h"

#define LEAVE_MB  40                         /* that much has to be left to the player when the effects have their memory */
#define SETTLE_MS 1200                       /* the player's type follows a choice on its own thread */
#define LOOK_MS   300
#define SAID_MS   8000                       /* a line that says what went, and why */
#define SHORT_MS  3000                       /* one that only answers a press */
#define BOTH_MS   300                        /* both BEAT keys down for so long: the page */
#define PART_STEP 5                          /* percent, for one step of the knob while a pad is held */
enum { REVERB = 1, TRANS = 2, PITCH = 8 };   /* the player's numbers for them */

static struct fx_ctl C;
static float g_mem[FXP_N * FX_MEM];          /* the second half is touched when chains are switched on for the first time */
static int g_ready, g_why;                   /* the keys and the page are there; FXS_ why our own effects are not */
static int g_off, g_may;                     /* the setting; page thread: not switched off, not a controller for a computer */
static int g_way = FXW_ECHO;                 /* page thread: the way out */
static int g_free;                           /* page thread: the Beat FX time is one set by hand (fxtime.c), not a beat */
static int g_open, g_line;                   /* page thread: the page is up; the line of MANUAL is */
static int g_chains, g_want_chains;          /* the row of chains: 0 off, 1 there, -1 there, but too little memory; the setting */
static int g_row;                            /* page thread: the same as g_chains */
static int g_more;                           /* the setting fx_more */
static int g_full, g_cfx;                    /* page thread: it is up over the whole screen; the COLOR FX it switched on, for as long as that is on */
static long g_cfx_at;
static char g_said[96]; static long g_said_at; static int g_side = 1;      /* page thread: what the page says for a moment, since when; the half the small page is over: 0 the upper one */
static int g_mine;                           /* the type the player was given here, while it stands there: FX ON/OFF ends a Color FX with it */
static long g_both;                          /* since when both BEAT keys are down, 0 = they are not */
static int g_decks, g_all, g_colors;         /* page thread: it is a page with both decks, or was when it was open last; all effects are in sight on it; so many COLOR FX are there */
static struct fx_bank g_bank[FXB_MAX]; static int g_banks, g_knob; static struct fx_guest_bank g_guest, g_snap, g_btn;
static int g_button = -1;                    /* sound thread -> page: the player's BEAT, by its own number, while an effect is on */
static rrp_evq g_ev;
enum { E_TURN, E_ROW, E_PUSH, E_BACK, E_OPEN, E_SHUT, E_PART, E_SPIN };
static struct fx_taps g_taps; static int g_one = 1;                          /* page thread: the pads that are down; a tap plays just that one */
static int g_stand = -1; static uint8_t g_amount[FXT_N];                     /* page thread: the stock effect the second one was put there for; how much of each, by the tile it was chosen by */
static long g_down_at; static int g_hold = -1, g_hold_f = -1, g_was_set, g_hold_off, g_beat_due;     /* page -> keys: the effect whose pad is held, -1 = none, and which of ours plays it (FXL_); back: BEAT was used for it */
#define SPIN_WAITS_MS 1000                   /* so long after an effect has ended SHIFT + FX ON/OFF is no BACKSPIN */
static long g_on_at;                         /* a Beat FX or a COLOR FX of the page was on, last seen then. The way out of ECHO OUT counts as on, a BACKSPIN from off does not */
static int g_hand;                           /* the page is up and TURN sets the speed of MANUAL */
static int g_part = 100;                                                     /* page -> sound: how much of the player's own effect, percent */

/* ---- sound thread ---- */
static float g_song;                         /* the song's peak in this block, before the player's own effect */
static struct fx_dry g_dry = { .mix = 1.f };
static void before(const float *music, int n)
{
    g_song = FX_GET(&C.tile) >= FXT_N ? fx_loudest(music, n) : 0.f;
    fx_dry_keep(&g_dry, music, n, FX_GET(&g_part));
}
static int type_of(uint32_t vt)              /* the player's number for the effect that is this object */
{
    static const uint32_t VT[9] = { 0, VT_BE_REVERB, VT_BE_TRANS, VT_BE_ROLL, VT_BE_FLANGER, VT_BE_ECHO, VT_BE_DELAY, VT_BE_SPIRAL, VT_BE_PITCH };
    for (int i = 1; i < 9; i++) if (vt == VT[i] + 8) return i;
    return 0;
}
static void play(void *mgr, float *music, int n, int ch, int next)
{
    static const int8_t PLACE[7] = { FXC_DECK1, FXC_DECK2, FXC_MIC, FXC_NONE, FXC_NONE, FXC_MASTER, FXC_AUX };
    static float level = 1.f, beats = 1.f;
    const char *o = *(const char *const *)((const char *)mgr + BEM_OBJ);
    struct fx_look k = { .ch = ch >= 0 && ch < 7 ? PLACE[ch] : FXC_NONE, .leaves = next != ch };
    float sr = 44100.f, f; uint32_t w;
    if (n <= 0 || n > 1024 || !o) return;
    w = U32(o, 4);
    if (w > 0x30000000u) memcpy(&f, &w, 4); else f = (float)w;
    if (f > 8000.f && f < 48500.f) sr = f;
    fx_dry_mix(&g_dry, music, n, FX_GET(&g_part), sr);
    fx_beat_now(&k.at, sr, n); fx_pads_beat((int)(1000.0 * (k.at.beats - (double)(long long)k.at.beats)));
    k.type = type_of(U32(o, 0)); k.trans = k.type == TRANS;
    k.on = I32(mgr, BEM_TYPE_NEXT) != 0 && U8(o, 56);
    if (k.on) {
        unsigned b = U32(o, BE_BUTTON), ms = U32(o, 28);
        FX_SET(&g_button, b < FX_LENGTHS ? (int)b : -1);
        memcpy(&f, o + 24, 4);
        if (f >= 0.f && f <= 1.f) level = f;
        if (FX_GET(&g_free) && ms >= 10 && ms <= 64000) beats = (float)ms * k.at.bpm / 60000.f;
        else if (b < FX_LENGTHS) beats = FX_LENGTH[b];
        else beats = FX_LENGTH[FX_LENGTHS - 1];
        if (k.type == REVERB || k.type == PITCH) beats = 1.f;            /* their BEAT is a percentage */
    }
    k.level = level; k.beats = beats; k.song = g_song;
    fx_ctl_run(&C, &k, sr, music, n);
}

/* The way out and how long BACKSPIN is are settings (fx_out, spin_beats). What is chosen on the page or by a pad is the setting from then on: one state, not two */
static int g_spin = 2;                       /* beats */
static void way_cfg(long now)
{
    static const char *const WORD[FXW_N] = { "cut", "echo out", "backspin" }; static long at; static int kept = -1; char v[16]; int is = -1, way;
    if (at && now - at < 400) return;
    at = now;
    for (int i = 0; xrr_cfg("fx_out", v, sizeof v) && i < FXW_N; i++) if (!strcmp(v, WORD[i])) is = i;
    if (is >= 0 && is != kept) FX_SET(&g_way, kept = is);
    else if ((way = FX_GET(&g_way)) != kept && kept >= 0) { kept = way; xrr_cfg_set("fx_out", WORD[way]); }
    else if (kept < 0) kept = FX_GET(&g_way);
    FX_SET(&g_spin, xrr_cfg("spin_beats", v, sizeof v) && v[0] >= '1' && v[0] <= '4' ? v[0] - '0' : 2);
}
/* BACKSPIN by its pad or by SHIFT + FX ON/OFF: however short the press, it spins to its end, then the song is there again. Held longer: quiet until it is let go.
 * With no Beat FX on it switches FX on for that, and off again (page thread: spin_from_off, spin_tick) */
static struct { long at; int ms, held, all; } g_back;      /* at: when it began, 0 = none; all: a COLOR FX goes with it */
static void spin_hold(int held) { FX_SET(&g_back.held, held); xrr_beatx_hold(held); }
static void spin_begins(int waits, int all)
{
    float bpm; __atomic_load(&C.bpm, &bpm, __ATOMIC_RELAXED);
    int ms = (int)(60000.f * (float)FX_GET(&g_spin) / (bpm > 20.f && bpm < 500.f ? bpm : 120.f));
    FX_SET(&g_back.ms, ms); FX_SET(&g_back.all, all);
    xrr_beatx_way(XRR_BEATX_BACKSPIN | (waits ? XRR_BEATX_WAITS : 0), (unsigned)ms);
    FX_SET(&g_back.at, xrr_now_ms() | 1);    /* last: spin_tick asks whether THIS one is over */
}
int fx_spins(void) { return FX_GET(&g_back.at) != 0; }
/* ---- key thread ---- */
static int way_begins(int way)               /* SHIFT + FX ON/OFF went down, or a pad: 1 = the player switches off now, 0 = when the button is let go */
{
    static unsigned echo, drop;
    if (way == FXW_ECHO) { FX_SET(&C.held, 1); FX_SET(&C.echo, ++echo); return 0; }
    if (way == FXW_BACKSPIN && FX_GET(&g_back.at)) { spin_hold(1); return 0; }      /* it spins already */
    FX_SET(&C.drop, ++drop);
    if (way == FXW_CUT) { xrr_beatx_way(XRR_BEATX_THROUGH, 0); return 1; }
    spin_hold(1); spin_begins(0, 0);
    return 0;
}
int xrr_fxpage_may(void) { return FX_GET(&g_may); }
/* BEAT < and >. Where BEAT is a choice of ours they go through it. Both at once open the page (page thread), and the step of the first
 * is taken back: ours here, the player's by rrfx, which gets the second one too */
static int beat_key(int k, unsigned op, int may, int held)
{
    static volatile int own[2], down[2]; static int was;
    const struct fx_def *f = fx_ctl_def(&C); int one = held ? -1 : FX_GET(&g_hold);
    if (one >= 0 && op == RRP_OP_DOWN) {                                 /* its pad is held: BEAT is for that one. Where it is a length it is the player's, as ever */
        down[k] = 1; FX_SET(&g_was_set, 1);
        if (FX_GET(&g_hold_off) || FX_GET(&g_beat_due)) {      /* its press switched it off: it is back first (beat_due) */
            __atomic_add_fetch(&g_beat_due, k ? 1 : -1, __ATOMIC_ACQ_REL); rrp_nap_end(&fx_nap);
            return rrp_press(&own[k], op, 1);
        }
        return rrp_press(&own[k], op, fx_ctl_step(&C, FX_GET(&g_hold_f), k ? 1 : -1));
    }
    int first = op == RRP_OP_DOWN && !down[!k], both = op == RRP_OP_DOWN && down[!k] && may && !xrr_page_open();
    int take = both ? own[!k] : first && may && !held && f && f->picks > 1;
    if (op == RRP_OP_DOWN) down[k] = 1; else if (op == RRP_OP_UP || op == RRP_OP_CANCEL) { down[k] = 0; FX_SET(&g_both, 0); }
    if (take && first) { int hand = fx_ctl_manual(&C); was = fx_ctl_choice(&C); fx_ctl_beat(&C, k ? 1 : -1); if (!hand && FX_GET(&g_open) && fx_ctl_manual(&C)) FX_SET(&g_hand, 1); }      /* on MANUAL: the knob is for it now */
    if (take && both) fx_ctl_beat(&C, was - fx_ctl_choice(&C));
    if (both) FX_SET(&g_both, xrr_now_ms() | 1);
    return rrp_press(&own[k], op, take);
}
/* One of our panels (platform/panel.h, where the build has it): TRACK MARK hides it and brings it back while something it switched on plays */
XRR_MAY_LACK(xrr_panel_add);
XRR_MAY_LACK(xrr_param_said);
XRR_MAY_LACK(xrr_panel_side);
XRR_MAY_LACK(xrr_panel_from);
XRR_MAY_LACK(xrr_panel_hint);
/* what TRACK MARK does now; "" = this build has no keys for panels (Studio puts a "?" there) */
static const char *panel_word(int up)
{
    const char *w = xrr_panel_hint && xrr_panel_side ? xrr_panel_hint(up) : "";
    return w[0] && w[1] ? w : "";
}
static int panel_up(void) { return FX_GET(&g_open) ? 1 : FX_GET(&g_may) && ((FX_GET(&g_mine) && xrr_beatfx_on() == 1) || FX_GET(&g_cfx)) ? 0 : -1; }
static void ask(int e, int d) { rrp_ev_push(&g_ev, e, d); rrp_nap_end(&fx_nap); }
static void panel_hide(void) { if (FX_GET(&g_open)) ask(E_SHUT, 0); }
static long g_wish;                          /* asked for while the menu was still going away: opens when it is gone */
static void panel_show(void)
{
    if (!FX_GET(&g_may) || FX_GET(&g_open)) return;
    if (xrr_page_open()) FX_SET(&g_wish, xrr_now_ms() | 1); else ask(E_OPEN, 0);
}
static const struct xrr_panel PANEL = { XRR_PANEL_FX, panel_up, panel_hide, panel_show };
static void of_no_deck(void) { if (xrr_panel_from && !FX_GET(&g_open)) xrr_panel_from(-1); }      /* the key that opens it is neither deck's */
void xrr_fxpage_open(void) { of_no_deck(); panel_show(); }      /* for a key another mod took: key thread only */
int xrr_fxpage_up(void) { return FX_GET(&g_open); }        /* for the tips: any thread */
int xrr_fxpage_decks(void) { return FX_GET(&g_open) && FX_GET(&g_decks); }                /* for CDJ View and VJ View: both decks go above it */
/* SHIFT held on the page, and nothing else done with it: the banks of the effect buttons show (fx_btn_swaps). A quick SHIFT + something shows nothing */
#define SWAP_MS 200
static long g_shift_at;                      /* atomic; 0 = not held, or used for something */
static int fx_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int shift[3], own_fx, own_push, own_back, own_open[4][3];
    static int cut, two, spun; const long now = xrr_now_ms();
    if (id == RRP_KEY_SHIFT) {
        int was = shift[1] || shift[2]; rrp_shift_track(shift, ch, op); int is = shift[1] || shift[2];
        if (is != was || !is) { FX_SET(&g_shift_at, is && FX_GET(&g_open) ? xrr_now_ms() : 0); rrp_nap_end(&fx_nap); }
        return 0;
    }
    if ((op == RRP_OP_DOWN || op == RRP_OP_TURN) && !(id >= RRP_KEY_PAD1 && id <= RRP_KEY_PAD4) && id != RRP_KEY_JOG && FX_GET(&g_shift_at)) FX_SET(&g_shift_at, 0);
    int held = shift[1] || shift[2], may = FX_GET(&g_may), down = op == RRP_OP_DOWN, page = FX_GET(&g_open);
    if (id >= RRP_KEY_CFX_FIRST && id <= RRP_KEY_CFX_LAST && ch < 3) {        /* each press comes for deck 1 and for deck 2 */
        int take = down && held && may && !xrr_page_open();
        if (take && ch == 1) { of_no_deck(); ask(E_OPEN, 0); }
        return rrp_press(&own_open[id - RRP_KEY_CFX_FIRST][ch], op, take);
    }
    if (id == RRP_KEY_FXON) {
        int lit = down && xrr_beatfx_on() == 1, take = lit && held && may && !FX_GET(&g_why), also = down && may && FX_GET(&g_cfx) && fx_color_on() == FX_GET(&g_cfx);
        int spin = down && held && may && !lit && !FX_GET(&g_why);      /* nothing is on that it could end: BACKSPIN, whatever ends an effect */
        int alone = also && !held && !lit;                                /* a Color FX of the page is all there is: the press is for that */
        /* soon: one had just ended, and this was meant to end it as well. Nothing, and the player does not get it: it would switch FX on */
        int soon = spin && !also && FX_GET(&g_on_at) && now - FX_GET(&g_on_at) < SPIN_WAITS_MS;
        if (soon) xrr_log("FX_PAGE SHIFT + FX ON/OFF %ld ms after an effect: no BACKSPIN", now - FX_GET(&g_on_at));
        if (lit || also) FX_SET(&g_on_at, now | 1);
        if (soon) { cut = 1; two = 0; spin = 0; }
        if (down) spun = spin;
        if (spin) { cut = 0; two = 0; spin_hold(1); ask(E_SPIN, 0); }
        if (take) { const int way = FX_GET(&g_way); cut = way_begins(way); two = also; spun = !cut && way == FXW_BACKSPIN; }
        if (alone) cut = 1;
        if (also && (!held || (take && cut))) fx_color_off();             /* and the player's own press switches its Beat FX off */
        if (!rrp_press(&own_fx, op, take || alone || spin || soon)) return 0;
        if (alone || soon) return 1;
        if (take) return cut ? 1 | XRR_KEY_TAP : 1;
        if (cut || (op != RRP_OP_UP && op != RRP_OP_CANCEL)) return 1;
        if (FX_GET(&C.held)) FX_SET(&C.held, 2);
        if (two) fx_color_off();
        int t, o; if (spun) spin_hold(0);
        if (spun && xrr_rrfx_info(&t, &o) >= 0) { rrp_nap_end(&fx_nap); return 1; }      /* the page thread switches off when it has spun to its end. Without rrfx it cannot: the player does, now */
        return xrr_beatfx_on() == 1 ? 1 | XRR_KEY_TAP : 1;
    }
    if (id == RRP_KEY_BEATL || id == RRP_KEY_BEATR) return beat_key(id == RRP_KEY_BEATR, op, may, held);
    if (id == RRP_KEY_KNOB && op == RRP_OP_TURN) {
        int d = *(const int32_t *)(key + 12) > 0 ? 1 : -1;
        if (page && !held && FX_GET(&g_hold) < 0 && FX_GET(&g_hand)) { fx_ctl_speed(&C, d); rrp_nap_end(&fx_nap); return 1; }
        if (page) { rrp_ev_push(&g_ev, held ? E_ROW : FX_GET(&g_hold) >= 0 ? E_PART : E_TURN, d); return 1; }
        if (!FX_GET(&g_line) || held || xrr_page_open() || (xrr_cdjview_lent && xrr_cdjview_lent())) return 0;
        fx_ctl_speed(&C, d);
        return 1;
    }
    if (id == RRP_KEY_KNOB || id == RRP_KEY_BACK) {
        if (down && page) ask(id == RRP_KEY_KNOB ? E_PUSH : E_BACK, held);
        return rrp_press(id == RRP_KEY_KNOB ? &own_push : &own_back, op, down && page);
    }
    if (down && page && rrp_close_key(id)) ask(E_SHUT, 0);
    return 0;
}

/* ---- the page's thread ---- */
static int  g_cur, g_goes;                   /* the cursor; an effect of the player's was chosen: its type, until it is there */
static long g_chosen;                        /* when that was, or a choice of ours */
static int  g_step, g_first;                 /* OWN is put together: 1 the first effect is asked for, 2 the second one, after g_first */

static int type_now(void) { int t = 0, on = 0; return xrr_rrfx_info(&t, &on) < 0 ? -1 : !on ? -2 : t; }     /* -1: no types here, -2: the menu's row Beat FX is at STOCK */
static int tile_now(int type)                /* what is on the controls */
{
    int t = FX_GET(&C.tile), x = 0;
    if (t >= 0) return t;
    if (g_goes) type = g_goes;
    if (!g_goes && !xrr_beatx_info(&x) && x) return x == XRR_BEATX_REVROLL ? FXT_REV_ROLL : -1;      /* chosen in the menu */
    for (int i = 0; i < FXT_N; i++) if (FX_TILE[i].stock && FX_TILE[i].stock == type) return i;
    return -1;
}
static const char *name_of(int i, char *o, size_t cap)
{
    if (i < FXT_N) return FX_TILE[i].name;
    struct fx_parts p = fx_parts(i, FX_GET(&C.own));
    fx_chain_name(o, cap, p.tile[0], p.tile[1]);
    return o;
}
static int in_place(int i)                   /* what beatx.c plays in the player's place for it: 0 = nothing, the player's own effect is the first or the only one */
{
    struct fx_parts p = fx_parts(i, FX_GET(&C.own));
    return p.stock ? 0 : FX_TILE[(int)p.tile[0]].ours < 0 ? XRR_BEATX_REVROLL : XRR_BEATX_THROUGH;
}
static int second(void);                     /* 1 = there is memory for a second effect */
static int take(int i, int type, long now)   /* 1 = it is on the controls now */
{
    struct fx_parts p = fx_parts(i, FX_GET(&C.own)); int chain = i >= FXT_N, to = p.stock ? p.stock : TRANS; static char n[24];      /* beatx.c keeps where the name is */
    if (p.tile[0] < 0 || type < 0 || (g_why && (chain || !p.stock)) || (chain && !(i == FXT_N + FX_OWN ? second() : g_row == 1))) return 0;
    if (type != to && xrr_rrfx_set_type(to) < 0) return 0;
    g_chosen = now; g_goes = p.stock; FX_SET(&g_mine, to);
    fx_ctl_take(&C, chain || !p.stock ? i : -1);
    if (!p.stock) xrr_beatx_page(in_place(i), name_of(i, n, sizeof n));
    xrr_log("FX_PAGE chosen: %s", name_of(i, n, sizeof n));
    return 1;
}
static void all_off(void)
{
    xrr_log("FX_PAGE off");
    if (xrr_beatfx_on() == 1) xrr_rrfx_switch(0);
    fx_color_off();
}
static int on_with(int i, int type, long now)                            /* this one plays, a Color FX beside it stays */
{
    if (!take(i, type, now)) return 0;
    if (FX_GET(&g_back.at)) { xrr_beatx_way(0, 0); FX_SET(&C.drop, 0); FX_SET(&C.quiet, 0); FX_SET(&g_back.at, 0); }      /* in the middle of a BACKSPIN: that is over, this one plays */
    if (xrr_beatfx_on() == 0) xrr_rrfx_switch(1);
    return 1;
}
static int both_on(int a, int b, int type, long now)                     /* these two, one after the other; b = -1: this one */
{
    if (type < 0 || (b >= 0 && !second())) return 0;
    fx_ctl_keep(&C); g_stand = -1;
    if (b < 0) return on_with(a, type, now);
    fx_ctl_own(&C, a, b);
    return on_with(FXT_N + FX_OWN, type, now);
}
static int plays(void) { return xrr_beatfx_on() == 1 && !FX_GET(&C.quiet); }      /* FX is on, and not only for a BACKSPIN from off */
static struct fx_parts playing(int type)     /* what is on, taken apart; nothing: tile[0] = -1 */
{
    return fx_parts(plays() ? tile_now(type) : -1, FX_GET(&C.own));
}
static struct fx_pair pair_of(struct fx_parts p)
{
    return (struct fx_pair){ p.tile[0], p.tile[1], (int8_t)(p.tile[1] >= 0 && g_stand >= 0 && FX_GET(&C.tile) == FXT_N + FX_OWN ? g_stand : -1) };
}
static void put(struct fx_pair p, int type, long now)                    /* that is on now, and nothing else */
{
    if (p.a < 0) xrr_rrfx_switch(0);
    else if (both_on(p.a, p.b, type, now)) g_stand = p.stand;
}
static int have_second(void);                /* the same as second(), nothing is taken: 1 there is, or nobody has asked yet */
static int room(void) { return !g_why && have_second(); }
static void says(const struct fx_join *j, int x, long now)
{
    fx_join_says(g_said, sizeof g_said, j, x); g_said_at = now;
    if (g_said[0]) xrr_log("FX_PAGE %s", g_said);
}
static void push_one(int x, int with, int type, long now)                /* with: beside what is on, else just that one, as a pad does */
{
    struct fx_pair p = pair_of(playing(type));
    if (fx_pair_has(&p, x)) {                    /* it goes, the other one plays on */
        xrr_log("FX_PAGE off: %s", FX_TILE[x].name);
        fx_pair_less(&p, x); put(p, type, now);
        return;
    }
    if (!with) { p = FX_PAIR_NONE; p.a = (int8_t)x; put(p, type, now); return; }
    struct fx_join j = fx_pair_add(&p, x, !g_why && (have_second() || second()) ? 2 : 0);
    put(p, type, now); says(&j, x, now);
}
/* a pad with an effect on it (fx_taps.h) */
/* An answer to a press: the foot of the page says it for as long as one reads it */
static void say_short(const char *t, long now) { snprintf(g_said, sizeof g_said, "%s", t); g_said_at = now - SAID_MS + SHORT_MS; }
static void instead(int x, const struct fx_pair *was, const struct fx_pair *p, long now)      /* one tapped alone took the place of another */
{
    char t[96]; int gone = was->a >= 0 && !fx_pair_has(p, was->a) ? was->a : was->b >= 0 && !fx_pair_has(p, was->b) ? was->b : -1;
    if (gone < 0 || !fx_pair_has(p, x)) return;
    snprintf(t, sizeof t, "%s in place of %s.   Both: hold one, tap the other", FX_TILE[x].name, FX_TILE[gone].name); say_short(t, now);
}
static void tap(const struct fx_pad *k, int x, int type, long now)
{
    struct fx_pair p = pair_of(playing(type)); const struct fx_pair was = p; struct fx_join j; int two = room();
    if (k->down) {
        g_down_at = now;
        if (!fx_taps_down(&g_taps, k->pad, x, g_one, two, &p, &j, now)) return;
        put(p, type, now);
        if (g_taps.p[k->pad].lit) xrr_log("FX_PAGE off: %s", FX_TILE[x].name);
        else if (!g_one || g_taps.p[k->pad].others) says(&j, x, now);
        else instead(x, &was, &p, now);
    } else if (fx_taps_up(&g_taps, k->pad, k->ms, g_one, two, &p, now)) {
        xrr_log(fx_pair_has(&p, x) ? "FX_PAGE %s alone" : "FX_PAGE off: %s", FX_TILE[x].name);
        put(p, type, now);
    }
}
static int g_again = -1; static long g_again_at;      /* its pad had switched it off, and the hand on it set it: it is on again, a moment before the player says so */
static void set_it(int x, long now)
{
    int type = type_now(); struct fx_pair p = pair_of(playing(type));
    if (!fx_taps_set(&g_taps, x, room(), &p)) return;
    g_again = x; g_again_at = now;
    xrr_log("FX_PAGE on again, its pad is held: %s", FX_TILE[x].name);
    put(p, type, now);
}
static void held(long now)                   /* which pad is held, for the keys, and what was done with it meanwhile */
{
    if (__atomic_exchange_n(&g_was_set, 0, __ATOMIC_ACQ_REL) && g_hold >= 0) set_it(g_hold, now);
    struct fx_pair p = pair_of(playing(type_now())); int x = fx_taps_held(&g_taps, &p), down = 0; const struct fx_pair *was = fx_taps_off(&g_taps, x);
    for (int i = 0; i < 8 && g_again >= 0; i++) down |= g_taps.p[i].cell == g_again;
    if (x < 0 && down && now - g_again_at < 400) x = g_again; else if (x >= 0 || !down) g_again = -1;
    FX_SET(&g_hold_off, was != NULL); if (was) p = *was;
    FX_SET(&g_hold_f, x < 0 ? -1 : FX_TILE[x == p.stand ? p.b : x].ours); FX_SET(&g_hold, x);
}
static void beat_due(long now)               /* BEAT of one that its own pad had switched off: once it is on again */
{
    static long since; int n = FX_GET(&g_beat_due), x = g_hold, f = g_hold_f; struct fx_pair p = pair_of(playing(type_now()));
    if (!n) { since = 0; return; }
    if (!since) since = now;
    if (x < 0 || now - since > 1000) { FX_SET(&g_beat_due, 0); return; }
    if (g_hold_off || !fx_pair_has(&p, x)) return;
    for (int i = 0; i < abs(n); i++) if (!fx_ctl_step(&C, f, n > 0 ? 1 : -1)) { xrr_rrfx_beat(n > 0 ? 1 : -1); }
    __atomic_sub_fetch(&g_beat_due, n, __ATOMIC_ACQ_REL);
}
static void part(int d, long now)            /* TURN while a pad is held */
{
    int x = FX_GET(&g_hold), to;
    if (x < 0) return;
    to = g_amount[x] + d * PART_STEP; g_amount[x] = (uint8_t)(to < 0 ? 0 : to > 100 ? 100 : to);
    set_it(x, now); g_said[0] = 0;                              /* the line at the foot is for this now */
}
static void amounts(int type)                /* to where they are played. What is not on the controls any more is whole again */
{
    int t = tile_now(type), stock = 100; struct fx_pair p = pair_of(fx_parts(t, FX_GET(&C.own)));
    for (int i = 0; i < FXT_N; i++) if ((!fx_pair_has(&p, i) && i != g_again && !fx_taps_off(&g_taps, i)) || (i == p.b && p.stand >= 0)) g_amount[i] = 100;
    for (int i = 0; i < 2; i++) {
        int x = i ? p.b : p.a, by = fx_pair_shown(&p, i);
        if (x < 0) continue;
        if (FX_TILE[x].ours >= 0) FX_SET(&C.part[(int)FX_TILE[x].ours], g_amount[by]); else stock = g_amount[by];
    }
    FX_SET(&g_part, stock);
}
static void push_color(int t, long now)
{
    int on = fx_color_on(); char was[16];
    if (on == t) { fx_color_off(); g_cfx = 0; return; }
    fx_color_name(on, was, sizeof was);
    fx_color_set(t); FX_SET(&g_cfx, t); g_cfx_at = now;
    if (on) { snprintf(g_said, sizeof g_said, "%s is off: only one COLOR FX at a time", was); g_said_at = now; }
}
static int cell_on(void) { static char n[FX_COLORS][14]; int on; return fx_color_all(n, &on) ? on - 1 : -1; }      /* which of all of them is on, -1 = none */
static void push_cell(int k, long now)       /* one of all of them (fx_on.h) */
{
    static char n[FX_COLORS][14]; char t[96]; int on = 0, all = fx_color_all(n, &on);
    if (on - 1 == k) { fx_color_off(); g_cfx = 0; return; }
    if (on > 0 && on <= all && k < all) { snprintf(t, sizeof t, "%s in place of %s: one COLOR FX at a time", n[k], n[on - 1]); say_short(t, now); }
    FX_SET(&g_cfx, fx_color_go(k)); g_cfx_at = now;
}
/* The places of the player's switch that one of ours plays: the banks of rrfx.h. rrfx asks on the message thread, right before the
 * player's type is TRANS: from then on the song passes there. The effect itself is this page's thread's, as every one that is chosen here */
static int g_lent;                           /* the song passes for one of a place */
static int tile_of(int t)                    /* rrfx's number -> the tile, -1 = none of ours */
{
    static const uint8_t T[XRR_RRFX_TYPES - XRR_RRFX_GATE] = { 7, FXT_REV_ROLL, 10, 5 };      /* TRANS GATE, REV ROLL, FILTER, CRUSH */
    return t >= XRR_RRFX_GATE && t < XRR_RRFX_TYPES ? T[t - XRR_RRFX_GATE] : -1;
}
int xrr_fxpage_ours(void) { return g_ready && !g_why && !FX_GET(&g_off); }
int xrr_fxpage_lend(int t)
{
    int i = tile_of(t);
    if (i < 0 || !xrr_fxpage_ours()) return 0;
    FX_SET(&g_lent, 1);
    xrr_beatx_page(in_place(i), FX_TILE[i].name);
    return 1;
}
void xrr_fxpage_moved(void) { rrp_nap_end(&fx_nap); }
static void from_place(int i, long now)      /* the switch has brought this one, or its place has it now */
{
    fx_ctl_keep(&C); g_stand = -1; g_goes = 0; g_chosen = now;
    fx_ctl_take(&C, i);
    xrr_beatx_page(in_place(i), FX_TILE[i].name);
    xrr_log("FX_PAGE the BEAT FX switch plays %s", FX_TILE[i].name);
}
/* the player's own switch, its type gesture and the menu go on working: whoever was last counts */
static void settle(int type, long now)
{
    static unsigned seen; unsigned moves = xrr_rrfx_moves();
    int t = FX_GET(&C.tile), x = 0, to, in, moved = moves != seen, here = moved ? tile_of(xrr_rrfx_here()) : -1; char n[24];
    seen = moves;
    if (here >= 0) { FX_SET(&g_mine, 0); from_place(here, now); return; }
    if (moved && FX_GET(&g_lent)) { FX_SET(&g_lent, 0); if (t < 0 && !g_goes) xrr_beatx_page(0, NULL); }      /* it moved on before this thread took it */
    if (moved) { FX_SET(&g_mine, 0); if (g_goes) { xrr_beatx_page(0, NULL); g_goes = 0; } }      /* what the switch brings there, TRANS too, counts from now on */
    if (g_mine && g_mine != type && now - g_chosen > SETTLE_MS) FX_SET(&g_mine, 0);
    if (g_goes && (type == g_goes || now - g_chosen > SETTLE_MS)) { xrr_beatx_page(0, NULL); g_goes = 0; }
    if (t < 0 || (!moved && now - g_chosen < SETTLE_MS)) return;
    to = fx_parts(t, FX_GET(&C.own)).stock; in = in_place(t);
    if (!to) to = TRANS;
    if (!moved && type == to && !xrr_beatx_info(&x) && x == in) return;
    fx_ctl_take(&C, -1);
    if (moved || type != TRANS || x == XRR_BEATX_THROUGH) xrr_beatx_page(0, NULL);
    xrr_log("FX_PAGE %s ends: %s", name_of(t, n, sizeof n), moved || type != to ? "another Beat FX was chosen on the player" : "changed in the menu");
}
static float length_of(const char *s)        /* "3/4 BEAT", "16 BEAT"; 0 = it is no length */
{
    float a = 0.f, b = 0.f;
    while (*s >= '0' && *s <= '9') a = a * 10.f + (float)(*s++ - '0');
    if (*s == '/') { s++; while (*s >= '0' && *s <= '9') b = b * 10.f + (float)(*s++ - '0'); }
    return strncmp(s, " BEAT", 5) ? 0.f : b > 0.f ? a / b : a;
}
static int row_of(int8_t *n);
static void look(struct fx_show *s, int type)
{
    const struct fx_def *f; float len, bpm, lv = xrr_beatfx_level();
    memset(s, 0, sizeof *s);
    s->cur = (uint8_t)g_cur; s->tile = (int8_t)tile_now(type); s->way = (uint8_t)g_way;
    s->why = (uint8_t)(type == -2 ? FXS_STOCK : g_why ? g_why : type < 0 ? FXS_NO_TYPES : FXS_OK);
    if (g_open && g_decks) {
        int at, y = fx_bank_of(g_bank, g_banks, g_cur, &at); s->deck = 1; s->banks = (uint8_t)g_banks; s->bank = (uint8_t)(y < 0 ? 0 : y); s->guest = g_guest; s->snap = g_snap; s->btn = g_btn; s->knob = (uint8_t)g_knob;
        for (int d = 0; d < 2; d++) { s->who[d] = (uint8_t)fx_pads_who(d); if (s->who[d] == FXP_PLAYER) snprintf(s->mode[d], sizeof s->mode[d], "%s", fx_pads_mode(d)); }
    }
    s->more = (uint8_t)FX_GET(&g_more); s->chains = (int8_t)g_row; if (g_cfx && fx_color_on() != g_cfx && xrr_now_ms() - g_cfx_at > 500) g_cfx = 0;
    if (g_open || g_cfx) fx_color_name(fx_color_on(), s->color, sizeof s->color);
    s->cmine = g_cfx != 0; s->all = (uint8_t)(g_decks && g_all);
    if (g_open && g_decks) { int on; g_colors = s->colors = (uint8_t)fx_color_all(s->col, &on); s->con = (uint8_t)on; }
    if (g_open && g_full) {
        int bank = 0, banks, there = 0, is = fx_color_on();
        if (!xrr_cfx_info(&bank, &banks, &there) && there) s->cbank = (uint8_t)(bank + 1);
        for (int i = 0; i < 4; i++) { fx_color_name(fx_color_button(i), s->cname[i], sizeof s->cname[i]); if (is && is == fx_color_button(i)) s->cfx = (uint8_t)(i + 1); }
    }
    long held_at = FX_GET(&g_shift_at);
    if (s->deck && !g_step && held_at && xrr_now_ms() - held_at >= SWAP_MS && (s->who[0] == FXP_FX || s->who[1] == FXP_FX)) { fx_btn_swaps(&s->swap); s->swap.on = 1; }
    snprintf(s->track, sizeof s->track, "%s", panel_word(g_open));
    s->pair = (uint8_t)room(); s->one = (uint8_t)g_one;
    { struct fx_pair p = pair_of(fx_parts(s->tile, FX_GET(&C.own))); int x = FX_GET(&g_hold); s->stand = (uint8_t)(p.stand + 1);
      for (int i = 0; i < 2; i++) if (fx_pair_shown(&p, i) >= 0) s->part[i] = (uint8_t)(1 + g_amount[fx_pair_shown(&p, i)]);
      if (x >= 0 && xrr_now_ms() - g_down_at >= FX_TAP_MS) s->hold = (uint8_t)(x + 1);
      const struct fx_pair *was = fx_taps_off(&g_taps, x); s->gone.is = was != NULL; s->gone.a = was ? was->a : -1; s->gone.b = was ? was->b : -1; }
    s->held = (uint8_t)fx_pads_held(); s->flash = (uint8_t)(xrr_now_ms() / 400 & 1);
    if (g_said[0] && xrr_now_ms() - g_said_at < SAID_MS) memcpy(s->said, g_said, strlen(g_said)); else g_said[0] = 0;
    s->own = (int16_t)FX_GET(&C.own); s->stays = (int8_t)fx_ctl_stays(&C); s->step = (uint8_t)g_step; s->first = (uint8_t)g_first;
    s->on = plays(); s->ch = (int8_t)FX_GET(&C.ch);
    s->level = (uint8_t)((lv >= 0.f && lv <= 1.f ? lv : 0.f) * 100.f + .5f);
    __atomic_load(&C.bpm, &bpm, __ATOMIC_RELAXED); s->bpm_x10 = (uint16_t)(bpm * 10.f + .5f); s->hide = xrr_practice_hides() != 0;
    f = fx_ctl_def(&C);
    s->picks = f ? (int8_t)f->picks : 0; s->beat = -1;
    if (f && f->picks) s->beat = (int8_t)fx_ctl_choice(&C);
    s->row = (int8_t)row_of(&s->rows); s->row_at = (int8_t)(s->rows ? fx_ctl_row_at(&C) : -1);
    s->ends = (uint8_t)(FX_GET(&C.held) == 1 ? FXW_ECHO + 1 : FX_GET(&g_back.at) ? FXW_BACKSPIN + 1 : 0); s->hand = (uint8_t)(g_open && FX_GET(&g_hand));
    if (g_open) { int a, b; s->ckon = (uint8_t)(fx_color_knob(0, &a) && fx_color_knob(1, &b)); if (s->ckon) { s->ck[0] = (int8_t)(a / 5 * 5); s->ck[1] = (int8_t)(b / 5 * 5); } }      /* a bar is 18 pixels long */
    if (!g_open || !xrr_param_said || !xrr_param_said(s->aux, sizeof s->aux)) s->aux[0] = 0;
    s->manual = (uint8_t)fx_ctl_manual(&C); s->speed = (uint8_t)FX_GET(&C.speed); s->waits = (uint8_t)(FX_GET(&C.waits) != 0); s->far = (uint8_t)(FX_GET(&C.far) / 10); if (g_full) s->far = (uint8_t)(s->far / 5 * 5);      /* the whole screen is not copied for each hundredth */
    if (!xrr_fxtime_says(s->value, sizeof s->value)) s->value[0] = 0;
    len = length_of(s->value);
    FX_SET(&g_free, s->value[0] && len == 0.f && (f ? !f->picks : s->tile >= FXT_N));
    if (s->value[0] == 0) __atomic_load(&C.beats, &len, __ATOMIC_RELAXED);
    if (!f || !f->picks) for (int i = 0; i < FX_LENGTHS; i++) if (len == FX_LENGTH[i]) s->beat = (int8_t)i;
}
/* the choices on the page, for the knob: *n of them, 0 = none. The small page has room for them only where BEAT needs none of its own */
static int row_of(int8_t *n)
{
    int k, f = fx_ctl_row(&C, &k), mine = fx_ctl_def(&C) == &FX_LIST[f < 0 ? 0 : f];
    if (f < 0 || g_why || (!g_full && !g_decks && !mine && !fx_parts(FX_GET(&C.tile), FX_GET(&C.own)).stock)) { *n = 0; return -1; }
    *n = (int8_t)k; return f;
}
/* the cursor. OWN is put together with it: only what can be the first, then only what can come after that. Rows that are off are left out, and so are settings the effect does not have */
static int can_go(int i)
{
    int8_t n;
    if (i >= FXT_BTN) return g_decks && !g_step && i < FXT_BTN + FXB_N && fx_btn_there(i - FXT_BTN);
    if (i >= FXT_SNAP) return g_decks && !g_step;
    if (i >= FXT_GUEST) return g_decks && !g_step && g_guest.tile[i - FXT_GUEST].name[0];
    if (i >= FXT_CFX) return g_decks && !g_step && i - FXT_CFX < g_colors;
    if (i == FXT_OFF && g_decks) return !g_step;
    if (i >= FXT_COLOR) return g_full && !g_step;
    if (i >= FXT_SET) return !g_step && row_of(&n) >= 0 && i - FXT_SET < n;
    if (i >= FXT_MORE && i < FXT_N && !FX_GET(&g_more)) return 0;
    if (g_step) return i < FXT_N && fx_chain_can(g_step == 1 ? i : g_first, g_step == 1 ? -1 : i);
    return i < FXT_N || i >= FXT_WAY || g_row;
}
/* the full page: the same, through its rows. d = the next one, or by rows: the place under it, and the choice that is set */
static void full_go(int d, int rows)
{
    struct fx_full_row r[FX_FULL_ROWS]; int n = fx_full_rows(r, FX_GET(&g_more), g_row), y = -1, x = 0;
    for (int i = 0; i < n; i++) for (int k = 0; k < r[i].n; k++) if (r[i].cell[k] == g_cur) { y = i; x = k; }
    if (y < 0) { g_cur = r[0].cell[0]; return; }
    if (!rows) for (;;) {
        x += d;
        if (x < 0 || x >= r[y].n) { y += d; if (y < 0 || y >= n) return; x = d > 0 ? 0 : r[y].n - 1; }
        if (can_go(r[y].cell[x])) { g_cur = r[y].cell[x]; return; }
    }
    for (y += d; y >= 0 && y < n; y += d) {
        int c = r[y].cell[0] == FXT_SET && fx_ctl_row_at(&C) >= 0 ? fx_ctl_row_at(&C) : x < r[y].n ? x : r[y].n - 1;
        for (int k = 0; k < r[y].n; k++) for (int s = -1; s < 2; s += 2) { int at = c + s * k; if (at >= 0 && at < r[y].n && can_go(r[y].cell[at])) { g_cur = r[y].cell[at]; return; } }
    }
}
static void go(int to, int d) { while (to >= 0 && to < FXT_SET + FXT_SETS && !can_go(to)) to += d; if (to >= 0 && to < FXT_SET + FXT_SETS) g_cur = to; }
static void go_row(int d)
{
    enum { SETS = FXT_ROWS + 2 };
    static const struct { uint8_t from, n; } ROW[SETS + 1] = { { 0, FXT_COLS }, { FXT_COLS, FXT_COLS }, { FXT_MORE, FXT_N - FXT_MORE }, { FXT_N, FX_CHAINS }, { FXT_WAY, FXW_N }, { FXT_SET, FXT_SETS } };
    int y = 0, c; while (y < SETS && g_cur >= ROW[y + 1].from) y++;
    c = y < SETS ? g_cur - ROW[y].from : g_way;
    for (int r = y + d; r >= 0 && r <= SETS; r += d) {
        int from = ROW[r].from, n = ROW[r].n;
        if (r == SETS && (c = fx_ctl_row_at(&C)) < 0) return;            /* the one it stands on */
        if (c >= n) c = n - 1;                                           /* the ways out are fewer: the last of them stands under the rest */
        for (int k = 0; k < n; k++) for (int s = 0; s < 2; s++) {        /* in that row the next one there is */
            int x = s ? c - k : c + k;
            if (x >= 0 && x < n && can_go(from + x)) { g_cur = from + x; return; }
        }
    }
}
/* ---- SNAPSHOTS (fx_snap.c): what is on, and all of it on again ---- */
static struct fx_snap g_to; static long g_to_at; static int g_to_left;        /* BEAT of the one that was called back: it follows once its effect is there; so many tries are left */
static int g_loop_on = -1;                   /* the deck whose snapshot loop runs, -1 = none */
static int choice_of(int t) { int f = t >= 0 ? FX_TILE[t].ours : -1; return f >= 0 && FX_LIST[f].picks ? FX_GET(&C.pick[f]) : -1; }
static void snap_look(int type, long now)
{
    struct fx_snap s = FX_SNAP_NONE; struct fx_parts p = playing(type); int on = 0, banks; char v[14];
    if ((s.a = p.tile[0]) >= 0) {
        struct fx_pair q = pair_of(p); s.b = p.tile[1]; s.stand = q.stand; for (int i = 0; i < 2; i++) if (fx_pair_shown(&q, i) >= 0) s.part[i] = g_amount[fx_pair_shown(&q, i)];
        fx_ctl_keep(&C); s.speed = (uint8_t)FX_GET(&C.speed);
        for (int i = 0; i < 2; i++) s.pick[i] = (int8_t)choice_of(p.tile[i]);
        if (type == REVERB || type == PITCH) { int is; if (!xrr_rrfx_percent(&is)) s.percent = (int16_t)is; }
        else if (!xrr_fxtime_says(v, sizeof v) || length_of(v) > 0.f) s.beat = (int8_t)FX_GET(&g_button);
    }
    if ((s.color = (int8_t)fx_color_on())) fx_color_name(s.color, s.cname, sizeof s.cname);
    int bank; if (!xrr_cfx_info(&bank, &banks, &on) && on) s.cbank = (int8_t)bank;
    int d = fx_loop_deck(FX_GET(&C.ch));
    if (fx_loop_now(d, s.loop)) { s.loop_deck = (int8_t)d; s.loop_ch = 1; }
    else if (fx_loop_now(!d, s.loop)) s.loop_deck = (int8_t)!d;
    fx_snap_look(&s, now); fx_snap_bank(&g_snap, g_cur >= FXT_SNAP && g_cur < FXT_BTN ? g_cur - FXT_SNAP : -1);
}
static void snap_go(const struct fx_snap *s, int type, long now)
{
    int bank, banks, on; static const uint16_t NO[2];
    if (s->cbank >= 0 && !xrr_cfx_info(&bank, &banks, &on) && on && bank != s->cbank) xrr_cfx_set_bank(s->cbank);
    if (s->color != fx_color_on()) { fx_color_set(s->color); FX_SET(&g_cfx, s->color); g_cfx_at = now; }
    for (int i = 0; i < 2; i++) { int t = i ? s->b : s->a; if (t >= 0 && s->pick[i] >= 0) fx_ctl_pick(&C, FX_TILE[t].ours, s->pick[i]); }
    if (s->a >= 0) { FX_SET(&C.speed, s->speed); g_to = *s; g_to_at = now; g_to_left = 3; if (!both_on(s->a, s->b, type, now)) { g_to_left = 0; snprintf(g_said, sizeof g_said, "This effect cannot play now"); g_said_at = now; }
        else { struct fx_pair q = { s->a, s->b, s->stand }; g_stand = s->stand; for (int i = 0; i < 2; i++) if (fx_pair_shown(&q, i) >= 0) g_amount[fx_pair_shown(&q, i)] = s->part[i]; } }
    else { if (xrr_beatfx_on() == 1) xrr_rrfx_switch(0); g_to_left = 0; }
    if (!s->loop[0]) {                              /* no loop: only the loop of the snapshot that is on now is ended */
        if (g_loop_on >= 0) { fx_loop_set(g_loop_on, NO); g_loop_on = -1; }
        return;
    }
    int d = s->loop_deck >= 0 && s->loop_deck < 2 ? s->loop_deck : fx_loop_deck(FX_GET(&C.ch));
    if (d != g_loop_on) { if (g_loop_on >= 0) fx_loop_set(g_loop_on, NO); g_loop_on = d; }
    if (!fx_loop_set(d, s->loop) && !g_said[0]) { snprintf(g_said, sizeof g_said, "The loop waits until DECK %d plays", d + 1); g_said_at = now; }
}
static void snap_beat(int type, long now)
{
    int is = FX_GET(&g_button), want = g_to.a >= 0 ? fx_parts(g_to.a, -1).stock : 0;
    if (!g_to_left || now - g_to_at < 200 || type != (want ? want : TRANS) || xrr_beatfx_on() != 1) { if (g_to_left && now - g_to_at > 2 * SETTLE_MS) g_to_left = 0; return; }
    g_to_at = now; g_to_left--;
    if (g_to.percent != FXP_NO_PERCENT) { int p; if (!xrr_rrfx_percent(&p) && p != g_to.percent) xrr_rrfx_set_percent(g_to.percent); else g_to_left = 0; }
    else if (g_to.beat >= 0 && is >= 0 && is != g_to.beat) xrr_rrfx_beat(g_to.beat - is);
    else g_to_left = 0;
}
static void snap_press(int i, int down, int ms, long now)
{
    struct fx_snap to; int was = g_snap.tile[i].is, empty = !strcmp(g_snap.tile[i].name, "KEEP"), type = type_now();
    if (down) g_said[0] = 0;
    int go_to = fx_snap_press(i, down, ms, now, &to, g_said, down ? sizeof g_said : 0);
    if (g_said[0] && down) { g_said_at = now; xrr_log("FX_PAGE snapshot %d: %s", i + 1, g_said); }
    if (down && empty && was != FXG_CANNOT) {                               /* its loop is the snapshot's from now on */
        int d = fx_loop_deck(FX_GET(&C.ch)); uint16_t n[2];
        if (fx_loop_now(d, n)) { g_loop_on = d; fx_loop_mine(d); }
        else if (fx_loop_now(!d, n)) { g_loop_on = !d; fx_loop_mine(!d); }
        else { g_loop_on = -1; fx_loop_mine(0); fx_loop_mine(1); }          /* no loop: no deck is claimed, least of all the other one */
    }
    if (!go_to) return;
    xrr_log("FX_PAGE snapshot %d %s", i + 1, down && was != FXG_ON ? "called back" : "over: as before");
    snap_go(&to, type, now);
}
/* ---- BUTTONS (fx_btn.c): a pad plays what its tile says, as the button itself does, for as long as it is held or until the next press ---- */
static void btn_press(int i, int down, int ms, long now)
{
    static uint8_t began[FXB_N]; int type = type_now(), beat = i >= FXBT_BEAT && i < FXBT_BANK, t = beat ? fx_btn_beat(i - FXBT_BEAT) : fx_color_button(i);
    int on = beat ? playing(type).tile[0] == t || playing(type).tile[1] == t : fx_color_on() == t;
    if (down) { fx_btn_end(0, NULL, 0); g_said[0] = 0; began[i] = !on; }
    if (i == FXBT_BANK) { if (down) { int b = 0, n = 0, o = 0; if (!xrr_cfx_info(&b, &n, &o) && o) { fx_btn_begin(i); fx_btn_turn(b < XRR_CFX_MINE ? 1 : -XRR_CFX_MINE); fx_btn_end(1, g_said, sizeof g_said); g_said_at = now; } } }
    else if (!down && (!began[i] || ms < FX_TAP_MS || !on)) return;
    else if (beat) push_one(t, 0, type, now);
    else push_color(t, now);
}
static void guest_press(int c, int down, int ms, long now)
{
    if (c >= FXT_BTN) btn_press(c - FXT_BTN, down, ms, now);
    else if (c >= FXT_SNAP) snap_press(c - FXT_SNAP, down, ms, now);
    else if (xrr_fxguest_press) xrr_fxguest_press(c - FXT_GUEST, down, ms);
}
static void push(int type, int shift, long now)
{
    int own = FX_GET(&C.own), lit = g_cur >= FXT_N && g_cur == tile_now(type) && plays();
    g_said[0] = 0;
    if (g_cur >= FXT_BTN) {
        if (fx_btn_edit() >= 0) { fx_btn_end(1, g_said, sizeof g_said); g_said_at = now; } else fx_btn_begin(g_cur - FXT_BTN);
    } else if (g_cur >= FXT_SNAP && shift) { if (fx_snap_empty(g_cur - FXT_SNAP, g_said, sizeof g_said)) g_said_at = now; }
    else if (g_cur >= FXT_GUEST) { guest_press(g_cur, 1, 0, now); guest_press(g_cur, 0, 0, now); }
    else if (g_step == 1) { g_first = g_cur; g_step = 2; if (own >= 0 && fx_chain_can(g_first, own >> 8) && can_go(own >> 8)) g_cur = own >> 8; else { g_cur = 0; go(0, 1); } }
    else if (g_step == 2) { int b = g_cur; g_step = 0; g_cur = FXT_N + FX_OWN; both_on(g_first, b, type, now); }
    else if (g_cur >= FXT_CFX) push_cell(g_cur - FXT_CFX, now);
    else if (g_cur == FXT_OFF) all_off();
    else if (g_cur >= FXT_COLOR) push_color(fx_color_button(g_cur - FXT_COLOR), now);
    else if (g_cur >= FXT_SET) { fx_ctl_row_set(&C, g_cur - FXT_SET); if (fx_ctl_manual(&C)) FX_SET(&g_hand, 1); }
    else if (g_cur >= FXT_WAY) FX_SET(&g_way, g_cur - FXT_WAY);
    else if (g_cur == FXT_N + FX_OWN && (own < 0 || shift)) { if (type >= 0 && !g_why && g_row == 1) { g_step = 1; g_cur = own >= 0 && can_go(own & 255) ? own & 255 : 0; } }
    else if (g_cur < FXT_N) push_one(g_cur, shift || !g_one, type, now);
    else if (lit) xrr_rrfx_switch(0);
    else on_with(g_cur, type, now);
}
/* ---- the pads (fx_pads.c) on the page WITH DECKS ---- */
static int sounds(int c)                     /* an effect, a pair, a COLOR FX */
{
    if (c >= FXT_CFX && c < FXT_END) return cell_on() == c - FXT_CFX;
    int type = type_now(); struct fx_parts p = playing(type);
    return c < FXT_N ? p.tile[0] == c || p.tile[1] == c : c < FXT_WAY && plays() && tile_now(type) == c;
}
static void spin_from_off(void)
{
    int x; if (FX_GET(&g_back.at) || xrr_beatx_info(&x) < 0) return;
    FX_SET(&C.quiet, 1);                     /* the effect that stands ready says nothing meanwhile */
    spin_begins(1, 0);
    xrr_log("FX_PAGE BACKSPIN with FX off: %d ms", FX_GET(&g_back.ms));
    xrr_rrfx_switch(1);
}
static void spin_tick(long now)              /* it has spun to its end, and its button is up: FX off */
{
    static long is, went, from; static int seen; long at = FX_GET(&g_back.at), on = xrr_beatfx_on() == 1;
    if (!at) return;
    if (at != is) { is = at; seen = 0; went = 0; }
    if (on && (!seen || FX_GET(&g_back.held))) { seen = 1; from = xrr_now_ms(); }      /* since it is on, and let go */
    if (seen ? !on || (went && now - went > 1000) : now - at > 800) {      /* it is off, by us or by the player's button; or it never went on */
        if (!seen) { xrr_beatx_way(0, 0); snprintf(g_said, sizeof g_said, "The Beat FX did not start"); g_said_at = now; }
        FX_SET(&C.quiet, 0); FX_SET(&g_back.at, 0);
    } else if (on && !went && !FX_GET(&g_back.held) && (xrr_beatx_way_over() || xrr_now_ms() - from > FX_GET(&g_back.ms) + 500)) {      /* the sound thread says so: FX may have gone on late. It says nothing where no sound comes by */
        went = now;
        if (FX_GET(&g_back.all)) all_off(); else xrr_rrfx_switch(0);
    }
}
static int way_pad(int way, long now)        /* CUT, ECHO OUT, BACKSPIN by its pad: what is on ends like that, now. 1 = when the pad is let go */
{
    if (way != FXW_BACKSPIN) FX_SET(&g_way, way);      /* BACKSPIN has a pad to be played: how an effect ends stays as it was chosen */
    g_said[0] = 0;
    if (g_why) return 0;
    if (xrr_beatfx_on() != 1) {
        if (way == FXW_BACKSPIN) { spin_hold(1); spin_from_off(); return 1; }
        int color = fx_color_on();
        xrr_log("FX_PAGE %s by its pad, %s", FX_WAY_NAME[way], color ? "only a COLOR FX is on" : "nothing is on");
        if (way == FXW_ECHO) say_short("No BEAT FX is on for ECHO OUT to end", now);
        else if (color) all_off();
        else say_short("Nothing is on for CUT to end", now);
        return 0;
    }
    if (!way_begins(way)) { if (way == FXW_BACKSPIN && !FX_GET(&C.quiet)) FX_SET(&g_back.all, 1); return 1; }
    all_off();
    return 0;
}
static void pads(long now)
{
    static uint8_t did[FXB_N];               /* what this press has begun and its release may end: 1 + the cell, 0 = nothing */
    struct fx_pad p;
    while (fx_pads_next(&p)) {
        int at, y = fx_bank_of(g_bank, g_banks, g_cur, &at), c = did[p.pad] - 1;
        if (p.down && p.shift) {
            did[p.pad] = 0; g_said[0] = 0; if (g_step) continue;
            int to = fx_btn_swap(p.pad, g_said, sizeof g_said);
            if (g_said[0]) g_said_at = now;
            if (to >= 0 && can_go(to)) { g_cur = to; g_knob = 0; }
        } else if (p.down) {
            c = g_bank[y < 0 ? 0 : y].cell[p.pad]; did[p.pad] = 0; g_knob = 0; FX_SET(&g_hand, 0);
            if (c == FXT_NONE || !can_go(c)) continue;
            if (c < FXT_N && !g_step) { g_cur = c; g_said[0] = 0; tap(&p, c, type_now(), now); continue; }
            int was = sounds(c), step = g_step;
            g_cur = c;
            if (c >= FXT_GUEST) { guest_press(c, 1, 0, now); did[p.pad] = (uint8_t)(c + 1); }
            else if (c >= FXT_WAY && c < FXT_SET) { if (way_pad(c - FXT_WAY, now)) did[p.pad] = (uint8_t)(c + 1); }
            else { push(type_now(), 0, now); if (!was && !step && sounds(c)) did[p.pad] = (uint8_t)(c + 1); }
        } else if (g_taps.p[p.pad].cell >= 0) tap(&p, g_taps.p[p.pad].cell, type_now(), now);
        else if (c >= 0) {
            did[p.pad] = 0;
            if (c >= FXT_GUEST) guest_press(c, 0, p.ms, now);
            else if (c >= FXT_CFX) { if (p.ms >= FX_TAP_MS && sounds(c)) push_cell(c - FXT_CFX, now); }
            else if (c == FXT_WAY + FXW_BACKSPIN) spin_hold(0);
            else if (c >= FXT_WAY) { if (FX_GET(&C.held)) FX_SET(&C.held, 2); all_off(); if (p.ms < FX_TAP_MS) say_short("Hold the pad of ECHO OUT: the song leaves as an echo", now); }
            else if (p.ms >= FX_TAP_MS && sounds(c)) xrr_rrfx_switch(0);
        }
    }
}
static void lights(const struct fx_show *s)              /* each pad as its tile in this bank */
{
    static const uint8_t AS[] = { [FXG_IDLE] = FXPL_THERE, [FXG_ON] = FXPL_ON, [FXG_ARMED] = FXPL_WAITS, [FXG_CANNOT] = FXPL_DARK };
    uint8_t is[FXB_N] = { 0 };
    for (int i = 0; i < FXB_N && s->swap.on; i++) if (s->swap.name[i][0][0]) is[i] = i == (s->swap.colors ? s->swap.color : -1) || i == 4 + s->swap.beat ? FXPL_ON : FXPL_THERE;
    for (int i = 0; i < FXB_N && s->deck && !s->swap.on; i++) {
        int c = g_bank[s->bank].cell[i];
        if (c == FXT_NONE) continue;
        is[i] = AS[fxd_tile_is(s, c)];
        if (is[i] == FXPL_THERE && fxd_calls(s, c)) is[i] = FXPL_WHITE;
    }
    fx_pads_light(is);
}
static int stands(int type)                  /* where the cursor goes for what is on the controls: the chain's tile where its row is, else the first of the two */
{
    int t = tile_now(type);
    return t >= FXT_N && !can_go(t) ? fx_parts(t, FX_GET(&C.own)).tile[0] : t;
}
/* Which half of the screen the small page may cover: panel.h says it, else the same rule */
static int side(void)
{
    struct rrp_transport tr[2]; struct rrp_mix m[2]; uint32_t seen; int plays[2], mode = 0;
    if (!xrr_cdjview_shows_any() || xrr_cdjview_info(&mode) < 0 || mode != 4) return 1;      /* STACKED (cdjview.c): deck 1 above, deck 2 below. All others: at the bottom */
    if (panel_word(1)[0]) return xrr_panel_side() != 0;
    for (int d = 0; d < 2; d++) { plays[d] = !rrp_deck_transport(d, &tr[d], &seen) && tr[d].playing; if (rrp_deck_mix(d, &m[d])) m[d].level = 0; }
    return plays[0] != plays[1] ? plays[0] : m[0].level >= m[1].level;
}
static void open_it(int type)                /* on what is on the controls; a COLOR FX that sounds alone goes first: push, and it is off */
{
    char v[16]; if (!xrr_cfg("fx_page_size", v, sizeof v)) snprintf(v, sizeof v, "%s", XRR_FXPAGE_SIZE);
    int full = !strncmp(v, "full", 4), on; FX_SET(&g_decks, !full && strcmp(v, "small")); FX_SET(&g_all, !strncmp(v, "all", 3));
    { static char n[FX_COLORS][14]; g_colors = g_decks ? fx_color_all(n, &on) : 0; }
    int at = stands(type), can = !xrr_page_open() && rrp_stock_play_screen() == 1 && (g_line || !xrr_knob_taken());
    if (!xrr_cfg("fx_tap", v, sizeof v)) v[0] = 0;
    g_one = strcmp(v, "stack") != 0; g_step = 0; g_full = full; g_side = g_decks || side(); g_said[0] = 0; g_knob = 0;
    if (can && at >= 0 && can_go(at)) g_cur = at;
    for (int i = 0, is = can && full && xrr_beatfx_on() != 1 ? fx_color_on() : 0; is && i < 4; i++) if (fx_color_button(i) == is) g_cur = FXT_COLOR + i;
    if (can && g_decks && xrr_beatfx_on() != 1 && cell_on() >= 0) g_cur = FXT_CFX + cell_on();
    FX_SET(&g_open, can);
    fx_pads_page(can && g_decks && xrr_cfg_on("fx_pads", 1) && !(xrr_cdjview_lent && xrr_cdjview_lent()), 1);
}
/* An effect of ours plays where the player has its TRANS. Before it goes, Beat FX goes off: else the song is chopped by a TRANS that nobody chose */
static void silent(int at) { if (at >= 0 && in_place(at) && type_now() == TRANS && xrr_beatfx_on() == 1) xrr_beatx_leave(); }
static void drop(int at)                     /* a row was switched off while something of it was on the controls: that is over */
{
    int in = in_place(at);
    silent(at); fx_ctl_take(&C, -1);
    if (in) xrr_beatx_page(0, NULL);
}
static void banks(void)
{
    int8_t n; struct fx_guest_bank g; memset(&g, 0, sizeof g);
    if (!xrr_fxguest_bank || !xrr_fxguest_bank(&g) || !g.name[0]) memset(&g, 0, sizeof g);
    if (g_open) fx_btn_look(&g_btn, g_cur >= FXT_BTN ? g_cur - FXT_BTN : -1);
    row_of(&n); g_guest = g; g_banks = (g_all ? fx_banks_sides : fx_banks)(g_bank, FX_GET(&g_more), g_colors, g_row, n, 1, g_btn.name[0] != 0, g.name[0] != 0);
}
static void events(int type, long now)
{
    int e, d, more = FX_GET(&g_more), t; long both = FX_GET(&g_both);
    way_cfg(now);
    if (both && now - both >= BOTH_MS) { FX_SET(&g_both, 0); if (g_open) { FX_SET(&g_open, 0); g_step = 0; } else if (g_may) { of_no_deck(); open_it(type); } }
    long wish = FX_GET(&g_wish); int menu = wish && xrr_page_open();
    if (wish && (!menu || now - wish > 600)) { FX_SET(&g_wish, 0); if (!menu && !g_open && g_may) open_it(type); }
    while (rrp_ev_pop(&g_ev, &e, &d)) {
        if (e == E_OPEN) { if (g_open) FX_SET(&g_open, 0); else open_it(type); }
        else if (e == E_PUSH && FX_GET(&g_hand)) FX_SET(&g_hand, 0);      /* TURN chooses effects again */
        else if (e == E_BACK && g_step && !d) { g_cur = g_step == 2 ? g_first : FXT_N + FX_OWN; g_step--; }      /* a step back, the page stays; with SHIFT it is the decks */
        else if (e == E_BACK && fx_btn_edit() >= 0) fx_btn_end(0, NULL, 0);          /* as it was, and the page stays */
        else if (e == E_BACK || e == E_SHUT) FX_SET(&g_open, 0);
        else if ((e == E_TURN || e == E_ROW) && fx_btn_edit() >= 0) fx_btn_turn(d);
        else if ((e == E_TURN || e == E_ROW) && g_decks) { g_cur = fx_bank_go(g_bank, g_banks, g_cur, d, e == E_ROW, can_go); g_knob = e == E_TURN; }
        else if (e == E_TURN) { if (g_full) full_go(d, 0); else go(g_cur + d, d); }
        else if (e == E_ROW) { if (g_full) full_go(d, 1); else go_row(d); }
        else if (e == E_PUSH) push(type, d, now);
        else if (e == E_PART) part(d, now);
        else if (e == E_SPIN) spin_from_off();
        if (e == E_ROW) FX_SET(&g_hand, 0);
        if (!g_open) { g_step = 0; fx_btn_end(0, NULL, 0); }
    }
    if (!g_open || g_cur != FXT_BTN + fx_btn_edit()) fx_btn_end(0, NULL, 0);
    if (FX_GET(&g_hand) && (!g_open || !fx_ctl_manual(&C))) FX_SET(&g_hand, 0);
    if (g_decks) banks();
    t = FX_GET(&C.tile);
    if ((t >= FXT_N && t != FXT_N + FX_OWN && !g_row) || (t >= FXT_MORE && t < FXT_N && !more)) drop(t);
    if (!g_row && g_step) g_step = 0;
    if (!can_go(g_cur)) { t = stands(type); g_cur = t >= 0 && can_go(t) ? t : 0; }                        /* the row is gone, or the setting with its effect */
}
/* The whole screen is ours, and the player says something in its bar that no strip of ours tells (warn.h): the page goes, as the menu does */
XRR_MAY_LACK(xrr_warn_tells);
static int player_speaks(void)
{
    static int said; int msg = rrp_stock_line(), fresh = msg > 0 && msg != said;
    said = msg;
    return fresh && (g_full || !g_side) && !(xrr_warn_tells && xrr_warn_tells(0, msg) && rrp_fb1_sign_room());
}
static void show(const struct fx_show *s)
{
    static const rrp_view *box, *line, *note;
    int changed = fx_draw_put(s), play = rrp_stock_play_screen() == 1 && !xrr_page_open(), view = xrr_cdjview_shows_any();
    if (player_speaks() || !play) FX_SET(&g_open, 0);
    static long decks; long now = xrr_now_ms();
    const rrp_view *page = &FX_VIEW[g_full ? FXV_FULL : g_side ? FXV_PAGE : FXV_TOP];
    if (g_open && g_full && now - decks >= 500) { decks = now; changed = 1; }      /* the line of the decks: their time goes on */
    if (g_open) box = xrr_box(page, changed || !box) ? page : NULL;
    else if (box) { xrr_box(NULL, 0); box = NULL; }
    /* over the player's column for the effects of this mod only: it says its own. While MANUAL has the knob the same box is a line of the menu's, which takes it */
    int own = play && !g_open && FX_GET(&C.tile) >= 0;
    const rrp_view *to = own && s->manual && s->on && (line || !xrr_knob_taken()) ? &FX_VIEW[view ? FXV_LOW : FXV_PANEL] : NULL;
    if (to) { int k = xrr_line(to, changed || to != line); line = k ? to : NULL; }
    else if (line) { xrr_line(NULL, 0); line = NULL; }
    FX_SET(&g_line, line != NULL);
    to = own && !view && xrr_note_mine(&FX_VIEW[FXV_PANEL]) ? &FX_VIEW[FXV_PANEL] : NULL;
    if (to) xrr_note(to, changed || !note); else if (note && xrr_note_mine(note)) xrr_note(NULL, 0);
    note = to;
    fx_sign_say(g_open, s->on, g_cfx, changed);
}
static void tick(long now)
{
    static long looked; struct fx_show s;
    int type = type_now();
    FX_SET(&g_may, !FX_GET(&g_off) && xrr_mods_on() && rrp_computer_mode() != 1);
    if (!g_may) FX_SET(&g_open, 0);
    if (plays() || FX_GET(&C.held) == 1 || FX_GET(&g_cfx)) FX_SET(&g_on_at, now | 1);      /* held stays at 2 once ECHO OUT was let go */
    g_row = FX_GET(&g_chains);
    if (!g_why && now - looked >= LOOK_MS) { looked = now; fx_beat_look(); }
    if (g_decks) banks();
    if (g_open && g_decks) snap_look(type, now);
    events(type, now); pads(now); fx_color_home(); spin_tick(now); held(now); beat_due(now); type = type_now(); settle(type, now); snap_beat(type, now); amounts(type);
    if (g_open && g_decks) { snap_look(type, now); fx_btn_look(&g_btn, g_cur >= FXT_BTN ? g_cur - FXT_BTN : -1); }
    look(&s, type); show(&s);
    if (!g_open) fx_pads_page(0, 0);
    lights(&s);
}
static void *page_thread(void *a)
{
    (void)a;
    xrr_thread_tag("fxpage", "xrr-fxpage");
    for (;;) {
        unsigned seen = rrp_nap_seen(&fx_nap);           /* a press ends the sleep: its effect is on at once */
        tick(xrr_now_ms());
        int ms = g_open ? 30 : 100;
        if (!rrp_nap(&fx_nap, seen, ms)) usleep((unsigned)ms * 1000);
    }
    return NULL;
}

/* ---- start ---- */
static const char *stock(void)               /* what is not as known, or NULL */
{
    static const struct { uint32_t a, w[3]; const char *n; } W[] = {
        { A_BE_GETBUTTON, { BE_GETBUTTON_W0, BE_GETBUTTON_W1, FX_BX_LR }, "BeatEffectManager::getBeatEffectBeatButton" },
        { A_BE_ISON, { BE_ISON_W0, BE_ISON_W1, FX_BX_LR }, "BeatEffectManager::isBeatEffectOn" },
    };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) { uint32_t w[3]; if (rrp_peek(W[i].a, w, 12) || memcmp(w, W[i].w, 12)) return W[i].n; }
    return fx_beat_check();
}
static int memory(float *mem, unsigned long bytes, const char *what)     /* 1 = there is enough, and it is ours from now on */
{
    char b[1024]; int fd = open("/proc/meminfo", O_RDONLY), n = fd < 0 ? -1 : (int)read(fd, b, sizeof b - 1);
    char v[8];
    if (fd >= 0) close(fd);
    b[n > 0 ? n : 0] = 0;
    unsigned long left = rrp_mem_left_mb(b, NULL), need = bytes / 1048576 + 1;
    if (left < LEAVE_MB + need || (xrr_cfg("fx_page_bench", v, sizeof v) && (!strcmp(v, "nomem") || (mem != g_mem && !strcmp(v, "nochain"))))) { xrr_log("FX_PAGE no memory for %s: %lu MB left, %lu needed and %d to stay free", what, left, need, LEAVE_MB); return 0; }
    memset(mem, 0, FX_MEM * sizeof *mem);
    xrr_log("FX_PAGE memory for %s: %lu MB of %lu left", what, need, left);
    return 1;
}
/* the memory of the second effect, once it is wanted for the first time: by the row of chains or by a push. The sound thread must not be the first to touch it */
static int g_second;                         /* 1 it is there, -1 too little was left */
static int second(void)
{
    static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER; int have;
    pthread_mutex_lock(&mx);
    if (g_second != 1) FX_SET(&g_second, g_ready && !g_why && memory(g_mem + FX_MEM, FX_MEM * sizeof *g_mem, "chains") ? 1 : -1);
    have = g_second == 1;
    pthread_mutex_unlock(&mx);
    return have;
}
static int have_second(void) { return FX_GET(&g_second) >= 0; }
/* the row of chains, a setting of its own: before the page's thread runs, then on the poll thread */
static void chains(int on)
{
    g_want_chains = on;
    FX_SET(&g_chains, !on || !g_ready ? 0 : !g_why && second() ? 1 : -1);
}
static int start(void)
{
    pthread_t th; pthread_attr_t at; const char *not; int x;
    if ((not = stock())) { xrr_log("FX_PAGE refused: %s is not stock", not); return -1; }
    if (xrr_bfx_install() != 0 || !xrr_bfx_op_hooked()) { xrr_log("FX_PAGE refused: no Beat FX hook"); return -1; }
    if (xrr_onkey_install() != 0) { xrr_log("FX_PAGE refused: KeyManager::onKey not stock"); return -1; }
    if (xrr_beatx_info(&x) < 0) g_why = FXS_NO_EXTRA;                        /* its hook and its history are what the page plays with */
    else if (!memory(g_mem, FX_MEM * sizeof *g_mem + xrr_beatx_memory(), "its effects") || xrr_beatx_ready() < 0) g_why = FXS_NO_MEMORY;
    else fx_beat_touch();
    fx_ctl_init(&C, g_mem); fx_taps_init(&g_taps); memset(g_amount, 100, sizeof g_amount);
    pthread_attr_init(&at); pthread_attr_setstacksize(&at, 64 * 1024); pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    int rc = pthread_create(&th, &at, page_thread, NULL);
    pthread_attr_destroy(&at);
    if (rc) { xrr_log("FX_PAGE refused: no thread (%d)", rc); return -1; }
    fx_color_check(); fx_loop_check();
    if (!g_why) { xrr_bfx_set_song(before); xrr_bfx_set_play(play); }
    g_ready = 1;
    xrr_onkey_subscribe(fx_key);
    if (xrr_onkey_claim(fx_pads_key)) xrr_log("FX_PAGE the pads are not connected: the knob chooses");
    if (g_want_chains) chains(1);
    if (xrr_panel_add) xrr_panel_add(&PANEL);
    xrr_log("FX_PAGE ready: SHIFT + a COLOR FX button%s", g_why ? ", the player's own effects only" : "");
    return 0;
}
/* the setting, also while it runs. Its memory is taken when it is on for the first time */
static void fxpage_live(int on)
{
    FX_SET(&g_off, !on);
    if (on) { if (!g_ready) start(); return; }
    if (g_ready && FX_GET(&g_back.at)) { spin_hold(0); xrr_beatx_leave(); }      /* a BACKSPIN ends here too */
    if (g_ready) silent(FX_GET(&C.tile));
    FX_SET(&g_may, 0); fx_ctl_take(&C, -1);
    if (g_ready) xrr_beatx_page(0, NULL);
}
static int fxpage_init(void)
{
    if (xrr_cfg_on("fx_page", 1)) return start();
    g_off = 1;
    return 0;
}

static int fxchains_init(void)
{
    if (!g_ready && !g_off) { xrr_log("FX_CHAINS refused: no FX page"); return -1; }
    chains(xrr_cfg_on("fx_chains", 0));
    return 0;
}

/* the row of the others */
static void more(int on) { FX_SET(&g_more, on); }
static int fxmore_init(void)
{
    if (!g_ready && !g_off) { xrr_log("FX_MORE refused: no FX page"); return -1; }
    more(xrr_cfg_on("fx_more", 1));
    return 0;
}

const xrr_module xrr_mod_fxmore = { "fx_more", 1, fxmore_init, NULL, 1, more, NULL };
const xrr_module xrr_mod_fxchains = { "fx_chains", 0, fxchains_init, NULL, 1, chains, NULL };
const xrr_module xrr_mod_fxpage = { "fx_page", 1, fxpage_init, NULL, 1, fxpage_live, NULL };
