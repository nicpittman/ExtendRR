/* acue.c -- ExtendRR: AUTO CUE comes back when Autoplay is switched off.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player switches AUTO CUE off on both decks when AUTO PLAY MODE goes on, and leaves it off when that goes off
 * again (rr108.h "autoplay"). So we note which decks had it when Autoplay goes on in the MODS menu, and when it goes
 * off there we switch it on again for those decks, once, through the player's own function.
 *
 *   - Only while both decks still have it off: otherwise a person has changed it since, and it stays as they left it.
 *   - Not after a power off (the note is in RAM), and not when Autoplay only ever went on in UTILITY or by My
 *     Settings: we do not know what was before.
 *   - A word of the player that is not stock: Autoplay works as before, AUTO CUE is not given back.
 * AUTO CUE counts at the next load, so a loaded track does not move. Message thread only: no lock.
 */
#include "../../core/xrr.h"
#include "../../platform/msgask.h"
#include "autoplay.h"
#include "acue.h"

#define FRESH_MS 250

typedef void (*fn_acue)(int deck, int on);
static int g_had;                        /* the decks to give it back to */

int xrr_acue_decks(void)
{
    static const uint32_t C[][2] = { AC_CODE };
    static int known;                    /* 1 yes, -1 no: the code does not change while it runs */
    int on = 0, v;
    if (!known) known = xrr_autoplay_words(C, (int)(sizeof C / sizeof *C), "AUTO CUE") ? 1 : -1;
    for (int d = 0; d < 2; d++) {
        int r = known > 0 ? xrr_player_setting(AC_SET_ID + d, &v) : -1;
        if (r < 0) return -1;
        if (r && v) on |= 1 << d;        /* no entry, or 0: off, as the player reads it */
    }
    return on;
}

void xrr_acue_switched(int on, int before)
{
    int had = g_had;
    g_had = on && before > 0 ? before : 0;
    if (on || !had) return;
    int now = xrr_acue_decks();
    if (now == 0) {
        for (int d = 0; d < 2; d++) if (had & 1 << d) CALL(fn_acue, A_UI_SET_ACUE)(d, 1);
        now = xrr_acue_decks() == had;
    } else now = -1;
    xrr_log("AUTOPLAY_ACUE deck %s: %s", had == 3 ? "1 and 2" : had == 1 ? "1" : "2", now < 0 ? "changed since, stays as it is" : now ? "on again" : "NOT on again");
}

/* The two rows in the menu, on its thread. What somebody sets there is what the key does (hold TIME MODE, SHIFT for one deck): the
 * player keeps it, and what we noted for Autoplay does not count any more. */
static int g_row = -1; static long g_row_ms;     /* read at most every FRESH_MS: the menu asks many times for one picture */
int xrr_acue_row(void)
{
    long now = xrr_now_ms();
    if (!g_row_ms || now - g_row_ms >= FRESH_MS) { g_row = xrr_acue_decks(); g_row_ms = now ? now : 1; }
    return g_row;
}
struct ask { int deck, on; };
static void *switch_it(void *arg) { const struct ask *a = arg; CALL(fn_acue, A_UI_SET_ACUE)(a->deck, a->on); g_had = 0; return NULL; }
int xrr_acue_set(int deck, int on)
{
    if (deck < 0 || deck > 1 || xrr_acue_decks() < 0) return -1;      /* < 0: a word of the player that is not stock */
    struct ask a = { deck, on != 0 };
    rrp_ask_with("AUTO CUE", switch_it, &a, sizeof a, RRP_ASK_MS);           /* whether it was done is read back */
    g_row_ms = 0;
    int now = xrr_acue_row(), ok = now >= 0 && (now >> deck & 1) == a.on;
    xrr_log("ACUE deck %d -> %s: %s", deck + 1, on ? "ON" : "OFF", ok ? "the player has it" : "NOT taken");
    return ok ? 0 : -1;
}
