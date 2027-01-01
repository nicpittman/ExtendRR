/* sync_back.h -- ExtendRR: AUTOMIX: SYNC that it took off a deck, and gives back. Part of automix.c, which includes it: its thread only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * SYNC holds its last tempo through every song that is loaded, as long as the other deck is not its MASTER. Where that would bring a song in too
 * fast, Automix takes it off (mix_door.h) and sets the tempo itself. When Automix is off again, SYNC is on again as the DJ had it: not while
 * that deck is heard, for its song would jump to the other tempo, and not if somebody has pressed SYNC there since.
 */
static uint8_t g_took;                           /* a deck's bit */
static long g_took_ms;
static int do_loose(void *c, int d)
{
    (void)c;
    if (xrr_glide_sync(d, 0)) { xrr_log("AUTOMIX deck %d: SYNC does not go off", d + 1); return -1; }
    g_took |= (uint8_t)(1 << d); g_took_ms = xrr_now_ms();
    return 0;
}
static void sync_hand(void) { if (g_l.touch == MXT_SYNC && g_l.touched < 2) g_took &= (uint8_t)~(1 << g_l.touched); }        /* from here on it is as the hand wants it */
static void sync_back(void)                      /* while Automix is off */
{
    for (int d = 0; d < 2; d++) {
        if (!(g_took & (1 << d))) continue;
        deck_full(d);
        const struct mx_deck *k = &g_l.d[d];
        if (!k->sync && k->plays && k->level >= MX_GONE && !k->shut) continue;
        g_took &= (uint8_t)~(1 << d);
        if (!k->sync) xrr_log("AUTOMIX deck %d: SYNC is on again, as it was%s", d + 1, xrr_glide_sync(d, 1) ? ": it does not go on" : "");
    }
}
