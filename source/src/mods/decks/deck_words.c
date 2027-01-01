/* deck_words.c -- ExtendRR: decks 3 and 4, two words on how a song stands, its clock and the headphones sign (deck_scene.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On their own, so that CDJ View's rows and columns can be had without the box for the player's own screen (deck_box.c).
 */
#include <stdio.h>
#include "deck_scene.h"

const uint16_t DK_PHONES[14] = { 0x07e0, 0x1ff8, 0x3c3c, 0x700e, 0x6006, 0xe007, 0xc003, 0xf00f, 0xf81f, 0xf81f, 0xf81f, 0xf81f, 0xf81f, 0x700e };
int dk_status(const struct dk_scene *q, int x, char *out, unsigned n)
{
    static const char *const T[] = { "PLAYING", "IN TIME", "OTHER BEAT", "AHEAD", "BEHIND", "OTHER TEMPO" };
    if (q->tip[x]) { snprintf(out, n, "VINYL: DECK %d", x + 3); return DK_CARE; }
    if (!q->there[x]) { *out = 0; return DK_PLAIN; }
    if (q->load[x] < 100 && !q->song[2 + x].total_ms) {
        int said = (q->box[0].song == x && q->box[0].bar >= 0) || (q->box[1].song == x && q->box[1].bar >= 0);      /* the filling bar says it */
        snprintf(out, n, "%s", said ? "" : "LOADING"); return DK_CARE;
    }
    if (!q->song[2 + x].playing) { snprintf(out, n, "NOT PLAYING"); return DK_PLAIN; }
    if (q->time[x] == DK_T_SOON) { snprintf(out, n, "STARTS IN %d", q->soon[x]); return DK_CARE; }
    snprintf(out, n, "%s", T[q->time[x]]);
    return q->time[x] == DK_T_IN ? DK_GOOD : q->time[x] == DK_T_NONE ? DK_PLAIN : DK_CARE;
}
void dk_clock(char out[12], const struct cdjv_deck *k, char *tenth)
{
    uint32_t left = k->total_ms > k->elapsed_ms ? k->total_ms - k->elapsed_ms : 0;
    if (left > 5999000) left = 5999000;
    if (!k->loaded || !k->total_ms) { snprintf(out, 12, "--:--"); *tenth = 0; return; }
    snprintf(out, 12, "%02u:%02u", (unsigned)(left / 60000), (unsigned)(left / 1000 % 60)); *tenth = (char)('0' + left / 100 % 10);
}
