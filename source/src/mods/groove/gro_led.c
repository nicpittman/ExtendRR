/* gro_led.c -- ExtendRR: the groovebox: the lights of a deck whose pads are the groove's. See gro_mod.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Deck 1: a part that plays, or rests in a break of the song, is lit; one that comes or goes with the next bar flashes; the others are dark. Deck 2: lit while there
 * is a key to take the chords from, and a held chord flashes. Green what sounds now, blue the rest. SLIP LOOP flashes slowly, the other three mode buttons are dark: the
 * player never does that. On top of everything else in the player's LED round, as the sample pad's lights (smp_led.c).
 */
#include "../stems/stemctl.h"
#include "gro_mod.h"

#define SETTLE 10                         /* polls: after the sample pad's */
#define BLUE   0x00a0ff
#define GREEN  0x28ff50                   /* it sounds, like its tile, and as on the FX page (beatx/fx_pads.c) */
typedef void (*fn_led)(void *player, void *ls);
static volatile fn_led g_next;            /* what the slot held */

static void show(void *player, void *ls)
{
    unsigned ch = *((volatile uint8_t *)player + UIP_CH); long t = xrr_now_ms(); struct gro_now now;
    if (*(volatile uint32_t *)player != UIP_VTBL || ch < 1 || ch > 2 || !GRO_GET(gro_dj.pads[ch - 1])) return;
    for (unsigned id = LED_HOTCUE; id <= LED_BEATJUMP; id++) sct_led(ls, id, ch, id == LED_SLIPLOOP && t / 400 % 2, 0, 0);
    gro_out_now(&now);
    int parts = GRO_GET(gro_dj.parts), rests = now.runs ? parts & ~now.live & ~now.may : 0; unsigned held = GRO_GET(gro_dj.held); int chords = gro_out_set_ready();
    for (unsigned n = 0; n < 4; n++) {
        int lit = ch == 1 ? (((parts ^ now.live) & ~rests) >> n & 1 ? t / 150 % 2 : parts >> n & 1) : chords && !((held | held >> GRO_CHORDS) >> n & 1 && t / 80 % 2);
        int sounds = now.runs && (ch == 1 ? parts >> n & now.live >> n & 1 : now.chord == (int)n + 1 || (held | held >> GRO_CHORDS) >> n & 1);
        sct_led(ls, LED_PAD1 + n, ch, lit, 0, sounds ? GREEN : BLUE);
    }
}
static void h_groove(void *player, void *ls)
{
    g_next(player, ls);
    if (player && ls) show(player, ls);
}
void gro_led_poll(void)
{
    static int polls; uint32_t was;
    if (polls > SETTLE || ++polls <= SETTLE) return;
    was = *(volatile uint32_t *)(uintptr_t)UIP_SLOT_LED; g_next = (fn_led)(uintptr_t)was;
    xrr_patch p = { UIP_SLOT_LED, was, (void *)h_groove, "ui::Player::checkLedStat (groovebox)" };
    if (!was || xrr_patch_all(&p, 1)) xrr_log("GROOVE no lights: the LED slot could not be patched. The pads and the screen work");
}
