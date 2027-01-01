/* xrr_mt.c -- the log's line for MASTER TEMPO: which deck, and whether it is on now.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   MASTER_TEMPO deck 1: off
 *   MASTER_TEMPO deck 2: on, not by its button        a test, or a song that came over from Deck 3
 *
 * The player is asked what is, not the finger what it wanted: SHIFT + MASTER TEMPO is the tempo glide's, and the left side's button is
 * Deck 3's while the hands are on it (deckc.c writes the same line for that one). Nothing changed = no line.
 * Looked at four times a second on the poll thread, and with every press on the key thread before the player gets it: what the press
 * before did is told then, so two quick presses are two lines. The sound thread has no part in it.
 */
#include "xrr.h"
#include "../platform/decks.h"

#define BUTTON_MS 1500                           /* a change so soon after a press is the button's */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct { int on; long pressed; } g_d[2] = { { -1, 0 }, { -1, 0 } };      /* -1: not known yet; 0: no press that waits for its line */

static void look(int d)
{
    struct rrp_tempo t; int was = g_d[d].on;
    if (rrp_deck_tempo(d, &t)) return;           /* cannot be read just now: what was told last still counts */
    g_d[d].on = t.master_tempo != 0;
    if (was < 0 || was == g_d[d].on) return;
    long at = __atomic_exchange_n(&g_d[d].pressed, 0, __ATOMIC_ACQ_REL);
    xrr_log("MASTER_TEMPO deck %d: %s%s", d + 1, g_d[d].on ? "on" : "off", at && xrr_now_ms() - at <= BUTTON_MS ? "" : ", not by its button");
}
void xrr_mt_tick(void)
{
    pthread_mutex_lock(&g_mx);
    for (int d = 0; d < 2; d++) look(d);
    pthread_mutex_unlock(&g_mx);
}
void xrr_mt_press(unsigned ch)                   /* the player gets this press after it */
{
    if (ch < 1 || ch > 2) return;
    if (!pthread_mutex_trylock(&g_mx)) { look((int)ch - 1); pthread_mutex_unlock(&g_mx); }      /* else the poll thread looks at this moment: the key does not wait */
    long now = xrr_now_ms();
    __atomic_store_n(&g_d[ch - 1].pressed, now ? now : 1, __ATOMIC_RELEASE);
}
