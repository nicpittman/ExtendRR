/* stems_host.c -- ExtendRR Studio: the stems module without its audio half.
 * Holding BEAT LOOP, the four pads, the mutes and the LEDs are ExtendRR' own
 * stemctl.c; this file tells it which deck has a track with stems, as stems.c's
 * worker and poll do. Nothing is mixed: Studio plays no audio. What the mix would get is kept for the panel and the tests, and the
 * timing is "checked" once the song has played for a moment, as on the player.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "player.h"
#include "../../source/src/mods/stems/stemctl.h"
#include "../../source/src/mods/stems/stemmix.h"
#include "../../source/src/mods/stems/stmdeck.h"
#include "../../source/src/platform/decks.h"
#include "../../source/src/mods/decks/decks.h"

int xd_get(int x, struct xd_info *out) __attribute__((weak));

int sim_track_stems(int kind, uint32_t id);        /* library_host.c */
int xrr_keep_state(int deck) __attribute__((weak));  /* keep/keep.h: 3 = its stick is gone and it plays on from memory */
void sct_start(int ok) __attribute__((weak));      /* newer stemctl.c: its thread waits until stems.c says the hooks are in */
static struct { uint32_t state, id; int kind; } g_seen[STM_DECKS];
static struct { uint32_t levels; int confirmed; long since; } g_mixes[STM_DECKS] = { { SMX_FULL, 0, 0 }, { SMX_FULL, 0, 0 }, { SMX_FULL, 0, 0 }, { SMX_FULL, 0, 0 } };
#define LOADS_MS 600                               /* the player reads the stems' lists from the stick */
#define CHECKS_MS 1500                             /* and compares them with the first moments of the song */

/* stemmix.c, as far as stemctl.c and the page ask it */
void smx_levels(int d, uint32_t levels) { if (d >= 0 && d < STM_DECKS) g_mixes[d].levels = levels; }
uint32_t smx_get_levels(int d) { return d >= 0 && d < STM_DECKS ? g_mixes[d].levels : SMX_FULL; }
int smx_confirmed(int d) { return d >= 0 && d < STM_DECKS && g_mixes[d].confirmed; }

static int g_off;                                  /* stems = off while running */

/* the song has stems: they are there after LOADS_MS, and heard once it has played for CHECKS_MS */
static void later(int d)
{
    struct rrp_transport t; uint32_t seen; long now = xrr_now_ms();
    if (g_seen[d].state != 18 || !g_mixes[d].since || g_mixes[d].confirmed) return;
    if (sct_why_now(d) == SCW_LOOKING) { if (now + g_mixes[d].since < LOADS_MS) return; g_mixes[d].since = now; sct_bank(d, 1); sct_why(d, SCW_THERE); }
    if (rrp_deck_transport(d, &t, &seen) || !t.playing) g_mixes[d].since = now;
    else if (now - g_mixes[d].since >= CHECKS_MS) { g_mixes[d].confirmed = 1; xrr_log("STEMS_SYNC deck %d confirmed (Studio sample data, no sound)", d + 1); sct_wake(); }
}
static void extra_poll(int d)
{
    const int x = d - STM_STOCK_DECKS;
    struct xd_info xi;
    if (!stm4_on() || !xd_get || xd_get(x, &xi)) {
        if (g_seen[d].state) { sct_reset(d, "stems4 = off or no extra deck"); sct_bank(d, 0); }
        memset(&g_seen[d], 0, sizeof g_seen[d]); g_mixes[d].confirmed = 0; g_mixes[d].since = 0;
        sct_why(d, SCW_NO_SONG);
        return;
    }
    const uint32_t state = xi.state >= XD_READY && xi.state <= XD_ENDED ? 18 : xi.state == XD_LOADING ? 7 : 0;
    if (state != g_seen[d].state || xi.id != g_seen[d].id || xi.kind != g_seen[d].kind) {
        int was = g_seen[d].state == 18;
        g_seen[d].state = state; g_seen[d].id = xi.id; g_seen[d].kind = xi.kind;
        g_mixes[d].confirmed = 0; g_mixes[d].since = 0;
        sct_why(d, xi.state == XD_FAILED ? SCW_GONE : state == 18 || state == 7 ? SCW_LOOKING : SCW_NO_SONG);
        if (state == 18) {
            int has = sim_track_stems(xi.kind, xi.id);
            sct_load(d);
            if (has) g_mixes[d].since = -xrr_now_ms(); else { sct_bank(d, 0); sct_why(d, SCW_NONE); }
            xrr_log("STEMS_BANK deck %d id %u: %s (Studio sample data, no sound)", d + 1, xi.id, has ? "listed in index.json" : "none");
        } else if (was) { sct_reset(d, state == 7 ? "track load" : "track unloaded"); sct_bank(d, 0); }
    }
    long now = xrr_now_ms();
    if (g_seen[d].state != 18 || !g_mixes[d].since || g_mixes[d].confirmed) return;
    if (sct_why_now(d) == SCW_LOOKING) { if (now + g_mixes[d].since < LOADS_MS) return; g_mixes[d].since = now; sct_bank(d, 1); sct_why(d, SCW_THERE); }
    if (xi.state != XD_PLAYING) g_mixes[d].since = now;
    else if (now - g_mixes[d].since >= CHECKS_MS) { g_mixes[d].confirmed = 1; xrr_log("STEMS_SYNC deck %d confirmed (Studio sample data, no sound)", d + 1); sct_wake(); }
}
static void stems_poll(void)
{
    if (g_off) return;
    for (int d = 0; d < 2; d++) {
        const sim_deck *s = &sim_decks[d]; const int gone = s->load_state == 18 && xrr_keep_state && xrr_keep_state(d) == 3;      /* as in stems.c: no stick, no stems */
        const uint32_t state = gone ? 0 : s->load_state;
        if (state == g_seen[d].state && s->id == g_seen[d].id && s->kind == g_seen[d].kind) { later(d); continue; }
        int was = g_seen[d].state == 18;
        g_seen[d].state = state; g_seen[d].id = s->id; g_seen[d].kind = s->kind;
        g_mixes[d].confirmed = 0; g_mixes[d].since = 0;
        sct_why(d, gone ? SCW_GONE : state == 18 || state == 7 ? SCW_LOOKING : SCW_NO_SONG);
        if (state == 18) {
            int has = sim_track_stems(s->kind, s->id);
            sct_load(d);
            if (has) g_mixes[d].since = -xrr_now_ms(); else { sct_bank(d, 0); sct_why(d, SCW_NONE); }
            xrr_log("STEMS_BANK deck %d id %u: %s (Studio sample data, no sound)", d + 1, s->id, has ? "listed in index.json" : "none");
        } else if (was) {
            sct_reset(d, state == 7 ? "track load" : "track unloaded");
            sct_bank(d, 0);
        }
    }
    for (int d = STM_STOCK_DECKS; d < STM_DECKS; d++) extra_poll(d);
    sct_poll();
}
static int stems_init(void)
{
    if (xrr_cfg_on("stemprobe", 0)) { xrr_log("STEMS refused: stemprobe is on (both hook getStreamAt); set stemprobe = off to use stems"); return SIM_REFUSED; }
    xrr_patch patch[] = { sct_led_patch() };
    if (xrr_patch_all(patch, 1) || xrr_onkey_install() || sct_init()) return -1;
    if (sct_start) sct_start(1);
    xrr_log("STEMS on in Studio: no sound; press BEAT LOOP = pads 1 vocal, 2 harmonics, 3 drums, 4 bypass");
    return 0;
}
/* stems = off while running: as stems.c does it, without the sound */
void sct_pause(int off) __attribute__((weak));
void sim_stems_live(int on)
{
    if (sct_pause) sct_pause(!on);
    g_off = !on;
    for (int d = 0; d < STM_DECKS; d++) if (on) g_seen[d].state = 0; else sct_bank(d, 0);
}
const xrr_module xrr_mod_stems = { "stems", 0, stems_init, stems_poll, 0, sim_stems_live };

/* For the panel: bit 0 stems pads on, 1-3 muted (vocal, drums, harmonics), 4 bypass. */
EXPORT(studio_stems) int studio_stems(int d)
{
    int on = 0, bypass = 0;
    unsigned muted = 0;
    if (d >= 0 && d < STM_DECKS) sct_state(d, &on, &muted, &bypass);
    return (on ? 1 : 0) | (int)(muted & 7) << 1 | (bypass ? 16 : 0);
}
/* What the mix gets: percent of vocal, drums, harmonics, 8 bits each (stemmix.h); bit 24: the timing is checked, so it is heard. */
EXPORT(studio_stems_mix) int studio_stems_mix(int d) { return (int)smx_get_levels(d) | smx_confirmed(d) << 24; }
/* The STEMS page: 1 = it is on the screen now, 0 = not. */
int xrr_stems_docks(void) __attribute__((weak));
EXPORT(studio_stems_page) int studio_stems_page(void) { return xrr_stems_docks && xrr_stems_docks(); }
