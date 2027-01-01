/* stockrest.c -- ExtendRR platform: the player's own PLAY screen rests while something of ours covers it.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player draws its PLAY screen 20 times a second, also where nobody sees it: with two songs about 45 of the 65 % of cpu0 that its
 * screen task takes are the two scrolling waveforms (*seen* in the CPU log of a unit, with and without them).
 *
 * It has a way of its own to leave them out. ui_PLAYMODE_Set asks Ui_CautionIDCheck_Browse first, and while a box of the player's is
 * up it takes the waveforms' window away instead of drawing it. We stand at that one call (rr108.h, SR_SITE), always ask the player,
 * and say "yes" as well while we cover the whole screen. All the rest of the picture goes on: numbers, texts, boxes and warnings,
 * READ ONLY (its time is counted while it is drawn), the queue, the timers and the Flip. Only these functions use what the left out
 * part works out (st_ui_playmode_wave_data, CODE).
 *
 * The window is cleared and drawn as a whole each time, so the first picture after a rest is complete. xrr_stock_whole() waits for it
 * before the cover goes. While the plane is dark, all mods are off or the setting is OFF, nothing is left out.
 */
#include "../core/xrr.h"
#include "../abi/rr108.h"
#include "display.h"
#include "peek.h"
#include "stockrest.h"
#include "screenrest.h"

#define WAKE_MS  160                             /* three pictures of the player's and a little */
#define STALE_MS 200                             /* no question for so long: the PLAY screen is not up */
#define DEF_REST 1                               /* what counts without the setting */

typedef int (*fn_check)(void);
static volatile int g_on;                        /* the setting */
static volatile int g_there;                     /* the player's code is the one we know: 1, else -1 */
static volatile int g_resting;                   /* the last picture had none */
static volatile long g_asked, g_wake;            /* the player's last question; somebody wants a whole picture since */
static volatile unsigned g_drawn, g_rested;

static int gate(void)                            /* screen task */
{
    int box = CALL(fn_check, SR_CHECK)();        /* always: it also puts the number of the box down for others */
    long now = xrr_now_ms(), wake = g_wake;
    g_asked = now;
    if (box || !g_on || (wake && now - wake < 2 * WAKE_MS) || !rrp_fb1_covers() || !xrr_mods_on()) { g_resting = 0; __atomic_add_fetch(&g_drawn, 1, __ATOMIC_RELEASE); return box; }
    g_resting = 1; g_rested++;
    return 1;
}

int xrr_stock_resting(void) { return g_there <= 0 ? -1 : g_resting && xrr_now_ms() - g_asked < STALE_MS; }
static int hooked(void)                          /* the hook goes in when somebody wants the rest: until then nothing of the player's is changed */
{
    static volatile int once, in;                /* 1 = in, -1 = refused */
    if (in || __atomic_exchange_n(&once, 1, __ATOMIC_ACQ_REL)) return in > 0;
    in = xrr_call_hook_plain(SR_SITE, SR_CHECK, (void *)gate) ? -1 : 1;
    if (in < 0) g_there = -1;
    return in > 0;
}
int xrr_stock_rest(int on)
{
    if (g_there <= 0) return -1;
    if (xrr_cfg_set("stock_covered", on ? "on" : "off")) return g_on;
    if (on && !hooked()) return g_there < 0 ? -1 : 0;
    return g_on = on != 0;
}
void xrr_stock_rest_count(unsigned *drawn, unsigned *rested) { *drawn = __atomic_exchange_n(&g_drawn, 0, __ATOMIC_ACQ_REL); *rested = __atomic_exchange_n(&g_rested, 0, __ATOMIC_ACQ_REL); }
void xrr_stock_whole(void)
{
    const int screen = xrr_screen_resting();
    if (xrr_stock_resting() <= 0 && !screen) return;
    long from = xrr_now_ms();
    g_wake = from ? from : 1;
    if (screen) { xrr_screen_whole(); return; }                        /* that one waits for the waveforms too */
    /* It asks before it draws: with the second question the picture of the first one is out */
    for (int asked = 0; asked < 2 && xrr_now_ms() - from < WAKE_MS; ) {
        long was = g_asked;
        usleep(5000);
        if (g_asked != was && !g_resting) asked++;
    }
}

static void follow(void)
{
    char v[16];
    int on = xrr_cfg("stock_covered", v, sizeof v) ? !strcmp(v, "rest") || !strcmp(v, "on") : DEF_REST;      /* rest, keep drawing: its words before test16 */
    g_on = on && g_there > 0 && hooked();
}
static int rest_init(void)
{
    char old[16];
    if (xrr_cfg("stock_covered", old, sizeof old) && (!strcmp(old, "rest") || !strcmp(old, "keep drawing"))) xrr_cfg_set("stock_covered", old[0] == 'r' ? "on" : "off");
    static const uint32_t CODE[][2] = SR_WORDS;
    for (unsigned i = 0; i < sizeof CODE / sizeof *CODE; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(CODE[i][0], &w) == 0 && w == CODE[i][1]) continue;
        xrr_log("STOCK_REST_REFUSED 0x%x holds %08x, expected %08x: the player's screen keeps drawing", (unsigned)CODE[i][0], (unsigned)w, (unsigned)CODE[i][1]);
        g_there = -1;
        return -1;
    }
    g_there = 1;
    return 0;
}
static void rest_poll(void)
{
    static int was;
    follow();
    int now = xrr_stock_resting() > 0;
    if (now != was) { static unsigned n; if (++n <= 10 || n % 100 == 0) xrr_log("STOCK_REST %s (%u)", now ? "the player's waveforms rest: they are covered" : "they are drawn", n); was = now; }
}
/* def_on 0, dynamic: always started, follows its setting itself */
const xrr_module xrr_mod_stockrest = { "stock_rest", 0, rest_init, rest_poll, 1, NULL, NULL };
