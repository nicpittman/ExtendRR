/* smp_beat.c -- ExtendRR: how long until the next beat, for a pad of the sample pad that starts on one.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The beat is the one of the sync master's grid while that deck plays; else of the other deck, if that one plays and has a grid. Where
 * a deck is comes from the player's own getters, as the launch on the bar and the pad lights read it (rr108.h; CODE). The answer counts
 * from the next block of sound, so the start is expected within two blocks (3 ms) of the beat; nobody has measured it on a unit yet.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../../ask/beatgrid.h"
#include "smp_int.h"

typedef long  (*fn_pe_ch)(void *pe, int ch);
typedef void *(*fn_pl_ptr)(void *pl);
static int g_ok;                          /* 0 not looked at, 1 good, -1 not the known player */

int smp_beat_ok(void)
{
    static const uint32_t W[][2] = SMP_BEAT_WORDS;
    if (g_ok) return g_ok > 0;
    g_ok = 1;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(W[i][0], &w) || w != W[i][1]) { xrr_log("SAMPLES no beats: 0x%x holds %08x, expected %08x. BEAT pads start at once", (unsigned)W[i][0], (unsigned)w, (unsigned)W[i][1]); g_ok = -1; }
    }
    return g_ok > 0;
}

struct src { uint32_t beats; struct bm_grid g; };
static int beat_read(void *ctx, uint32_t i, struct bm_beat *out) { return rrp_peek(((struct src *)ctx)->beats + 8 * i, out, 8); }
static int32_t of_deck(uint32_t pe, int d, int bars)      /* bars: until the next first beat of a bar */
{
    struct src s; uint32_t list = 0, pl = 0, vt = 0, bp, w[6], bar = 0; unsigned raw = 0; int unit = 0; int64_t beat = 0;
    if (!(CALL(fn_pe_ch, A_PE_ISPLAY)((void *)(uintptr_t)pe, d) & 0xff) || rrp_peek_word(pe + PE_PLAYERS, &list) || !list
        || rrp_peek_word(list + 4 * (uint32_t)d, &pl) || !pl || rrp_peek_word(pl, &vt) || vt != PLE_VTBL) return -1;
    bp = (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)((void *)(uintptr_t)pl);
    if (!bp || rrp_peek(bp, w, sizeof w) || !w[0]) return -1;
    uint32_t a = w[BP_BEATS / 4], z = w[BP_BEATS / 4 + 1];
    if (!a || z <= a || (z - a) % 8 || rrp_deck_bpm(d, &raw, &unit) <= 0) return -1;
    uint32_t bpm = raw * (unit == 10 ? 10u : 1u);                          /* x 100, with the tempo slider */
    s.beats = a; s.g = (struct bm_grid){ .read = beat_read, .ctx = &s, .n = (z - a) / 8, .offset_ms = (int32_t)w[BP_OFFSET / 4] };
    if (bpm < 2000 || bpm > 99900 || bm_grid_at(&s.g, (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)((void *)(uintptr_t)pe, d), &beat, &bar)) return -1;
    if (bars && (bar < 1 || bar > 4)) return -1;
    uint64_t left = 65536 - (uint32_t)(beat & 0xffff) + (bars ? (4 - bar) * 65536u : 0);
    return (int32_t)(left * 264600000u / bpm / 65536);      /* a beat is 60 x 44100 / BPM frames */
}
static int32_t next(int bars)
{
    uint32_t pe = 0; struct rrp_status st; int first = 0;
    if (g_ok <= 0 || rrp_peek_word(PE_CELL, &pe) || !pe) return -1;
    if (!rrp_deck_status(1, &st) && st.master) first = 1;
    int32_t n = of_deck(pe, first, bars);
    return n >= 0 ? n : of_deck(pe, first ^ 1, bars);
}
int32_t smp_next_beat(void) { return next(0); }
int32_t smp_next_bar(void) { return next(1); }           /* stems/stempage.c */
