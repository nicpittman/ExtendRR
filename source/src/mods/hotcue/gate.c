/* gate.c -- ExtendRR: gate cue. A hot cue on a deck that stands still plays as long as its pad is held.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * gate_cue = on. The press is the player's own: it starts at the hot cue at once. We add what the player does not do when the
 * pad comes up: the deck stops, without the VINYL STOP time, and stands at that hot cue again.
 *   more pads    the last one that comes up counts; before that the player itself goes on with the pad still held
 *   PLAY         while a pad is held: the deck plays on. That press is kept, as for the player it would be a pause
 *   CUE, a pad mode key, another track, SLIP on: the player's own way, nothing is stopped by us. A pad with its deck's SHIFT does not count
 * A deck that plays already, or a pad without a hot cue, is not touched. We only ever stop a deck that plays.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/peek.h"
#include "cue.h"
#include "../../ask/busy.h"

#define LATE_MS 600                              /* a start the player had put off (SYNC) may come after the release */
typedef long (*fn_pe_ch)(void *pe, int ch);
typedef int  (*fn_pause)(void *dj, int ch, int brake, int sound, int c);
typedef void (*fn_setpos)(void *pl, long pos, int flag);
enum { NONE, HELD, AFTER };                      /* AFTER: let go, for LATE_MS */
static struct { volatile int st, own; int pads; volatile uint32_t track; volatile int32_t at; volatile long t; } g_g[2];      /* pads: bits of those that are down.
                                                    The key thread writes it all; the poll thread copies what it needs, then takes AFTER away */
static int g_ready, g_refused;
static unsigned g_n;

static int wanted(void) { return xrr_mods_on() && xrr_cfg_on("gate_cue", 0); }
static int cas(int d, int from, int to) { return __atomic_compare_exchange_n(&g_g[d].st, &from, to, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE); }
static int ask(uint32_t getter, int d) { uint32_t e = 0; return rrp_peek_word(PE_CELL, &e) || !e ? -1 : (CALL(fn_pe_ch, getter)((void *)(uintptr_t)e, d) & 0xff) != 0; }
static void forget(int d) { if (!cas(d, HELD, NONE)) cas(d, AFTER, NONE); }

static void stop(int d, int late, int32_t at, long t)
{
    uint32_t ui, inn, dj = 0; void *own = xrr_dj(), *pl = hotcue_player(d);
    if (!pl || rrp_deck_innards(d, &ui, &inn) || rrp_peek_word(inn + PI_DJ, &dj) || !dj || (void *)(uintptr_t)dj != own) { xrr_log("GATE deck %d: the player's engine is not where it should be, the deck plays on", d + 1); return; }
    CALL(fn_pause, A_DJ_PAUSE)(own, d, 0, 1, 0);
    int still = ask(A_PE_ISPLAY, d);
    if (!still) CALL(fn_setpos, A_PL_SETPOS)(pl, at, 0);
    if (++g_n <= 20 || g_n % 50 == 0 || still || late) xrr_log("GATE deck %d: %s after %ld ms, %s %d.%03d s (%u)", d + 1, late ? "started only after the release," : "let go", xrr_now_ms() - t, still ? "it did NOT stop, cue at" : "stopped, back at", (int)g_g[d].at / 44100, (int)(g_g[d].at % 44100 * 10 / 441), g_n);
}
XRR_MAY_LACK(xrr_fxpage_takes);      /* ../beatx/fx_pads.h */
static int gate_key(unsigned id, unsigned ch, unsigned op, const uint8_t *key)
{
    static volatile int shift[3];
    (void)key;
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    if (ch < 1 || ch > 2) return 0;
    int d = (int)ch - 1, down = op == RRP_OP_DOWN;
    if (id == RRP_KEY_PLAY) {
        int take = down && cas(d, HELD, NONE);
        if (down) forget(d);
        return rrp_press(&g_g[d].own, op, take);
    }
    if (down && (id == RRP_KEY_CUE || (id >= RRP_KEY_HOTCUE && id <= RRP_KEY_SLIPLOOP))) forget(d);
    if (id < RRP_KEY_PAD1 || id > RRP_KEY_PAD4) return 0;
    int p = (int)(id - RRP_KEY_PAD1), bit = 1 << p; int32_t at;
    if (down) {
        if (xrr_fxpage_takes && xrr_fxpage_takes(d, id)) return 0;      /* it plays an effect, or chooses a bank of them */
        cas(d, AFTER, NONE);
        if (shift[ch]) return 0;                 /* the player deletes that hot cue; a pad that is held goes on */
        g_g[d].pads |= bit;
        if (wanted() && !ask(A_PE_ISPLAY, d) && !ask(A_PE_ISSLIPON, d) && (g_g[d].track = hotcue_track(d)) && hotcue_at(d, p, &at)) { g_g[d].at = at; g_g[d].t = xrr_now_ms(); cas(d, NONE, HELD); }
    } else if ((op == RRP_OP_UP || op == RRP_OP_CANCEL) && g_g[d].pads & bit) {
        if (g_g[d].pads &= ~bit) return 0;
        if (g_g[d].st != HELD || hotcue_track(d) != g_g[d].track || ask(A_PE_ISSLIPON, d) || !hotcue_at(d, p, &at)) { forget(d); return 0; }
        g_g[d].at = at;
        if (ask(A_PE_ISPLAY, d) == 1) stop(d, 0, at, g_g[d].t);      /* a deck that never started stays as it is: the player ignores a pad in some states */
        g_g[d].t = xrr_now_ms(); cas(d, HELD, AFTER);
    }
    return 0;
}

/* ---------------------------------- the module ------------------------------ */
static int gate_init(void)
{
    static const uint32_t C[][2] = { GATE_CODE };
    return hotcue_known() && hotcue_words(C, (int)(sizeof C / sizeof *C), "GATE") ? 0 : -1;
}
static void gate_poll(void)                      /* the keys come with the first ON */
{
    for (int d = 0; d < 2; d++) {
        if (g_g[d].st != AFTER) continue;
        int32_t at = g_g[d].at; long t = g_g[d].t;
        int over = xrr_now_ms() - t > LATE_MS || hotcue_track(d) != g_g[d].track;
        if ((over || ask(A_PE_ISPLAY, d) == 1) && cas(d, AFTER, NONE) && !over) stop(d, 1, at, t);
    }
    if (g_ready || g_refused || !wanted()) return;
    if (xrr_onkey_install()) { g_refused = 1; xrr_log("GATE_REFUSED no keys"); return; }
    g_ready = 1; xrr_onkey_subscribe(gate_key);
    xrr_log("GATE ready: a hot cue on a standing deck plays while its pad is held");
}
static void gate_live(int on) { if (on) gate_poll(); }      /* a pad that is down while it is switched off still stops its deck */
const xrr_module xrr_mod_gate = { .name = "gate_cue", .init = gate_init, .poll = gate_poll, .dynamic = 1, .live = gate_live };
