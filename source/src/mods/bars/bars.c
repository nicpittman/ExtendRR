/* bars.c -- ExtendRR: bar numbers on the player's own waveforms.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * bar_numbers = on: the number of each bar above both waveforms of the PLAY screen, and a thin line at the bar.
 *
 * The player draws both waveforms into one window, from nothing, in every frame, and unlocks the window at one place
 * (rr108.h, "bars"). There the picture is finished and still ours to draw in: bars_unlock() takes that call, adds the
 * numbers and unlocks. Where the bars are is the player's own table, one byte for each waveform entry, that it draws
 * its beat ticks from; position, zoom and playhead are the ones it just used. So numbers and ticks agree, also with
 * Playhead LEFT, a moved grid, or the 3-band waveform.
 *
 * Until it is asked for the first time nothing of the player is changed, only checked. The drawing: bars_draw.c.
 * Log: BARS on / off, BARS_REFUSED.
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "bars_draw.h"

#define W(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define MOST (150u * 3600 * 10)                  /* entries: ten hours */
typedef int (*fn_unlock)(void *win);

static volatile int g_on;
static int g_hooked;

/* The player used every one of these words for the picture that is in the window now, on this thread. */
static void lane(uint16_t *px, int d)
{
    static struct bars_count count[2];
    uint32_t st = WV_ST + (uint32_t)d * 32, own = W(st + 4), rec = own ? W(own) : 0, head = W(BARS_HEAD);
    struct bars_deck b;
    if (!rec || !W(rec) || W(rec) > MOST || !W(rec + BARS_TABLE)) return;                      /* no track, or none of its beats yet */
    if ((head & 0xfffff000u) != BARS_HEAD_W) return;
    b.beat = (const uint8_t *)(uintptr_t)W(rec + BARS_TABLE); b.n = W(rec);
    memcpy(&b.zoom, (const void *)(uintptr_t)(st + BARS_ZOOM), 4);
    if (!(b.zoom > 0.05f && b.zoom < 64)) return;
    unsigned turn = (head >> 8 & 15) * 2, low = head & 255;
    b.head = (int32_t)(turn ? low >> turn | low << (32 - turn) : low);                         /* cmp r3, #column */
    uint32_t pos = W(st + BARS_POS);
    if (pos > MOST * 20) return;
    b.from = W(BARS_MODE + (uint32_t)d * BARS_MODE_STRIDE) == 3 ? -(int32_t)pos - b.head : (int32_t)pos - b.head;      /* 3: before the start of the track */
    bars_draw(px, d, &b, &count[d]);
}
/* in place of the player's DS_GR_UnlockWindow; sp: its stack */
static int bars_unlock(void *win, const uint8_t *sp)
{
    if (g_on && win) {
        uint16_t *px = *(uint16_t *const *)(sp + BARS_SP_PIXELS);                              /* NULL: it got no picture to draw in */
        if (px && (uint32_t)(uintptr_t)px == W(WV_ST + 0x44)) for (int d = 0; d < 2; d++) lane(px, d);
    }
    return CALL(fn_unlock, DS_GR_UNLOCK)(win);
}

static int bars_init(void)
{
    static const uint32_t KNOWN[][2] = BARS_WORDS;
    for (unsigned i = 0; i < sizeof KNOWN / sizeof *KNOWN; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(KNOWN[i][0], &w) == 0 && w == KNOWN[i][1]) continue;
        xrr_log("BARS_REFUSED 0x%x holds %08x, expected %08x -- no bar numbers", (unsigned)KNOWN[i][0], (unsigned)w, (unsigned)KNOWN[i][1]);
        return -1;
    }
    return 0;
}
static void bars_poll(void)
{
    static int failed;
    int on = xrr_mods_on() && xrr_cfg_on("bar_numbers", 0);
    if (on == g_on || failed) return;
    if (on && !g_hooked) {
        if (xrr_call_hook(BARS_SITE, DS_GR_UNLOCK, (void *)bars_unlock) != 0) { failed = 1; xrr_log("BARS_REFUSED the unlock call is not stock -- no bar numbers"); return; }
        g_hooked = 1;
    }
    g_on = on;
    xrr_log("BARS %s", on ? "on" : "off");
}

static void bars_live(int on) { (void)on; bars_poll(); }

/* def_on 0, dynamic: always started, follows the setting itself */
const xrr_module xrr_mod_bars = { "bar_numbers", 0, bars_init, bars_poll, 1, bars_live };
