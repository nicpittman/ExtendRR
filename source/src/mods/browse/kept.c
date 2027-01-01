/* kept.c -- ExtendRR: the folder "IN MEMORY" on the first page of the song list, beside the sticks: the songs that Song rescue
 * keeps (../keep), one for each deck, with how much of each.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * LOAD works in it as in every list, while the song's stick is in. With the stick out a row says so and loads nothing: what is in memory is
 * the bytes of the file, for the deck that has it open. A load needs more: the player looks the song up in the stick's own library (grid, cues, waveform)
 * and opens the file anew by its name, and both are on the stick. Setting: rescue_list.
 */
#include <stdio.h>
#include <string.h>
#include "../../core/xrr.h"
#include "../keep/keep.h"
#include "kept.h"
#pragma weak xrr_kept
#pragma weak xrr_keep_mb
#pragma weak xrr_keep_free
#pragma weak xrr_keep_runs

#define LOOK_MS 500
enum { DECKS = 4 };
static struct xrr_played g_k[DECKS];
static int g_n, g_mb, g_left;

static void words(const struct xrr_kept *k, int d, char *o, size_t n)      /* 16 letters fit */
{
    if (k->sign == KEEP_SIGN_ALL) snprintf(o, n, "Deck %d: all", d + 1);
    else if (k->sign == KEEP_SIGN_OUT) snprintf(o, n, "Deck %d: USB out", d + 1);
    else if (k->sign == KEEP_SIGN_BACK) snprintf(o, n, "Deck %d: USB back", d + 1);
    else snprintf(o, n, "Deck %d: %d%%%s", d + 1, k->percent, k->sign == KEEP_SIGN_LEFT ? " out" : "");
}
int brw_kept_tick(long now)
{
    static long looked; static struct xrr_kept k; static struct xrr_played is[DECKS]; int n = 0;
    if (looked && now - looked < LOOK_MS) return 0;
    looked = now;
    if (xrr_kept && xrr_keep_runs && xrr_keep_runs() && xrr_cfg_on("rescue_list", 0)) for (int d = 0; d < DECKS; d++) {
        if (!xrr_kept(d, &k) || !k.percent) continue;
        struct xrr_played *p = &is[n++]; memset(p, 0, sizeof *p);
        p->nr = (unsigned)d + 1; p->id = k.id; p->at = (uint32_t)k.len; p->kind = (uint8_t)k.kind; snprintf(p->title, sizeof p->title, "%s", k.title);
        words(&k, d, p->artist, sizeof p->artist);
    }
    if (n) { g_mb = xrr_keep_mb(); g_left = xrr_keep_free(); }
    if (n == g_n && !memcmp(is, g_k, (size_t)n * sizeof *is)) return 0;
    memcpy(g_k, is, (size_t)n * sizeof *is); g_n = n; return 1;
}
int brw_kept_count(void) { return g_n; }
const struct xrr_played *brw_kept(int i) { return &g_k[i]; }
void brw_kept_says(char *o, unsigned n) { snprintf(o, n, "%d MB used, %d MB free", g_mb, g_left); }
