/* dc_meter.c -- ExtendRR, decks 3 and 4: the level lights beside a channel's TRIM show the deck that the hands are on.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * After VINYL the left side's TRIM, EQ, FADER and headphones CUE are Deck 3's, the right side's are Deck 4's (dc_left.c), but the lights between them
 * still showed the player's own channel. The player takes them from two numbers in a record of its own (rr108.h, MXLEVEL_CODE). With every refresh of the
 * lights, on that thread, the deck's own level stands there while the player looks, and what was there comes back right after it: so the steps, the
 * colours and the held peak are the player's. The level is the one before the fader, with TRIM in it, as on the player's channels. EQ is not in it.
 *
 * With MIC KNOBS the channel stays the player's, and so do its lights. If the player's code is not the known one, nothing is touched.
 */
#include "deckc_int.h"
#include <math.h>
#include "../../platform/peek.h"

static volatile int g_level[DC_OURS] = { DC_METER_NOT, DC_METER_NOT };      /* by side; the thread of the lights must not wait for a lock */
int dc_meter_db(float peak)                      /* as LevelMeter::GetLevel (0x75d9c) */
{
    if (!(peak > .0001f)) return -60;
    const float db = 20.f * log10f(peak) + 21.f;
    return db > 24.f ? 24 : (int)floorf(db);
}
void dc_meter_look(int ours)                     /* every 10 ms, with the lock, the deck in work; ours: this side's channel is this deck's now */
{
    __atomic_store_n(&g_level[D.n], !ours ? DC_METER_NOT : D.x.state == XD_PLAYING ? dc_meter_db(D.x.peak * D.trim) : -60, __ATOMIC_RELAXED);
}
void dc_meter_lend(volatile int32_t *rec, int after)        /* the record: four words a channel, the first two are what the lights show */
{
    static int32_t was[DC_OURS][2]; static int lent[DC_OURS];
    for (int s = 0; s < DC_OURS; s++) {
        volatile int32_t *const r = rec + 4 * s;
        if (after) { if (lent[s]) { r[0] = was[s][0]; r[1] = was[s][1]; lent[s] = 0; } continue; }
        const int l = dc_mode_now() == DC_OFF ? DC_METER_NOT : __atomic_load_n(&g_level[s], __ATOMIC_RELAXED);
        if (l == DC_METER_NOT) continue;
        was[s][0] = r[0]; was[s][1] = r[1]; r[0] = r[1] = l; lent[s] = 1;
    }
}
static void meter(void *mixer, int after)
{
    if (mixer && U32(mixer, MX_REC)) dc_meter_lend((volatile int32_t *)(uintptr_t)U32(mixer, MX_REC), after);
}
void dc_meter_in(void)                           /* once, when the mixer's lights are ours to look at (dc_left.c) */
{
    static const struct { uint32_t a, w[4]; } W[] = { MXLEVEL_CODE };
    static int done;
    if (done) return;
    done = 1;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        uint32_t w[4];
        if (rrp_peek(W[i].a, w, sizeof w) || memcmp(w, W[i].w, sizeof w)) { xrr_log("DECKC leaves the level lights to decks 1 and 2: 0x%x is not stock", W[i].a); return; }
    }
    xrr_led_around(meter);
}
