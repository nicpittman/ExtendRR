/* dc_pads.c -- ExtendRR, deck 3: its pads and loop buttons, as those of decks 1 and 2 (stock: PlayerInnards::onKey_Pad). Pure, dc_core.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * HOT CUE: A to D, pressed again E to H. BEAT LOOP: 2, 4, 8, 16 beats, again 1/8, 1/4, 1/2, 1; the same pad again ends the loop. BEAT JUMP: 1 and 2
 * beats back and on, again 4 and 8. LOOP IN, LOOP OUT, RELOOP/EXIT, and the CALL buttons halve and double a loop that runs.
 * SLIP LOOP: 1/16, 1/8, 1/4, 1/2 of a beat, again 1, 2, 1/3, 3/4, as long as the pad is held; then the song goes on where it would be without
 * it. Of several pads the latest counts.
 * An empty pad of HOT CUE sets one, SHIFT + pad deletes it: only for this song on deck 3, nothing goes to the stick.
 * CALL without a loop, while it stands: the memory cue before or after this place (dc_cue.c). What is not there says so and does nothing.
 */
#include <stdio.h>
#include "dc_core.h"

static const int16_t LOOP[2][4] = { { 64, 128, 256, 512 }, { 4, 8, 16, 32 } };           /* 32nds of a beat */
static const int16_t SLIP[2][4] = { { 2, 4, 8, 16 }, { 32, 64, DC_THIRD, 24 } };
static const int8_t  JUMP[2][4] = { { -1, 1, -2, 2 }, { -4, 4, -8, 8 } };

int dc_pads_key(struct dc *h, const struct dc_in *in, int key, int shift)
{
    int pad = key - DC_K_PAD, m = h->pads.mode, op = DC_C_NONE, v = 0, why = 0, n = 0;
    int del = shift && pad >= 0 && pad < 4 && m == DC_PADS_HOT;                  /* SHIFT + pad deletes a hot cue, as on decks 1 and 2 */
    if (!in->hop || (shift && !del) || (key == DC_K_SLIPLOOP && in->hop < 2)) why = DC_W_NOT_HERE;
    else if (key >= DC_K_HOTCUE && key <= DC_K_SLIPLOOP) {
        int to = key - DC_K_HOTCUE;
        if (to == m) h->pads.page[to] ^= 1;
        h->pads.mode = (uint8_t)to; why = DC_W_PADS; n = to * 2 + h->pads.page[to];
    } else if (in->x == DC_X_LOADS) why = DC_W_LOADS;
    else if (in->x < DC_X_STANDS) why = DC_W_NO_SONG;
    else if (in->give) { why = DC_W_H_GIVE; n = in->give_to + 1; }               /* its place is being measured, or the room hears the other deck already */
    else if (in->x == DC_X_PLAYS && in->follow == DC_FW_WILL) { why = DC_W_G_PLAY; n = 1; }              /* it waits for its bar */
    else if (pad >= 0 && pad < 4) {
        int p = h->pads.page[m];
        if (m == DC_PADS_HOT) { op = del ? DC_C_UNCUE : DC_C_HOT; v = p * 4 + pad; } else if (m == DC_PADS_LOOP) { op = DC_C_LOOP; v = LOOP[p][pad]; } else if (m == DC_PADS_JUMP) { op = DC_C_JUMP; v = JUMP[p][pad]; }
        else if (in->loop == 2 && !h->pads.n) why = DC_W_LOOP_FIRST;
        else { op = DC_C_SLIP; v = SLIP[p][pad]; }
    } else if (h->pads.n) why = DC_W_H_NOT;                                      /* a pad of SLIP LOOP is held */
    else if (key == DC_K_LOOPIN) op = DC_C_IN;
    else if (key == DC_K_LOOPOUT) op = DC_C_OUT;
    else if (key == DC_K_RELOOP) op = DC_C_EXIT;
    else if (in->loop == 2) { op = DC_C_SIZE; v = key == DC_K_CALLNEXT; }        /* 1/2X and 2X, as on decks 1 and 2 */
    else if (in->x == DC_X_PLAYS) why = DC_W_MEM_STAND;
    else { op = DC_C_CALL; v = key == DC_K_CALLNEXT; }
    if (op && op != DC_C_HOT && op != DC_C_UNCUE && op != DC_C_CALL && in->x != DC_X_PLAYS) { why = DC_W_G_PLAY; n = 0; }
    if (op == DC_C_SLIP && !why) { dc_pads_up(h, -1 - pad); int i = h->pads.n < 4 ? h->pads.n++ : 3; h->pads.slip[i].pad = (uint8_t)pad; h->pads.slip[i].n32 = (int16_t)v; }
    if (why) dc_say_why(h, in, why, n); else { h->why = 0; dc_order(h, op, v); }
    return 1;
}
void dc_pads_up(struct dc *h, int pad)           /* -1 - pad: only forgotten */
{
    int i = 0, last, off = pad < 0 ? -1 - pad : pad;
    while (i < h->pads.n && h->pads.slip[i].pad != off) i++;
    if (i == h->pads.n) return;
    last = i == --h->pads.n;
    for (; i < h->pads.n; i++) h->pads.slip[i] = h->pads.slip[i + 1];
    if (last && pad >= 0) dc_order(h, DC_C_SLIP, h->pads.n ? h->pads.slip[h->pads.n - 1].n32 : 0);          /* back to the pad that is held still */
}
/* "LOOP 4 BEATS", "LOOP 1/2 BEAT" */
void dc_loop_text(int n32, char *o, unsigned n)
{
    if (n32 >= 32 && n32 % 32 == 0) snprintf(o, n, "LOOP %d BEAT%s", n32 / 32, n32 == 32 ? "" : "S");
    else if (n32 == DC_THIRD || n32 == 24) snprintf(o, n, "LOOP %s BEAT", n32 == 24 ? "3/4" : "1/3");
    else if (n32 > 0 && 32 % n32 == 0) snprintf(o, n, "LOOP 1/%d BEAT", 32 / n32);
    else snprintf(o, n, "LOOP");
}
int dc_pads_say(int why, int k, char *o, unsigned n)             /* 0 = not one of these */
{
    static const char *const PADS[] = { "PADS: HOT CUE A TO D, AGAIN: E TO H", "PADS: HOT CUE E TO H, AGAIN: A TO D", "PADS: LOOP 2, 4, 8, 16 BEATS, AGAIN: SHORT", "PADS: LOOP 1/8 TO 1 BEAT, AGAIN: LONG",
                                        "PADS: JUMP 1 OR 2 BEATS, AGAIN: 4, 8", "PADS: JUMP 4 OR 8 BEATS, AGAIN: 1, 2",
                                        "HOLD A PAD: SLIP LOOP 1/16 TO 1/2 BEAT", "HOLD A PAD: SLIP LOOP 1, 2, 1/3, 3/4" };
    switch (why) {
    case DC_W_PADS:    snprintf(o, n, "%s", PADS[k >= 0 && k < 8 ? k : 0]); return 1;
    case DC_W_H_GIVE:  snprintf(o, n, "NOT NOW: SONG MOVES TO DECK %d", k); return 1;
    case DC_W_H_CUE:   snprintf(o, n, "THIS SONG HAS NO HOT CUE %c", 'A' + (k & 7)); return 1;
    case DC_W_H_SET:   snprintf(o, n, "HOT CUE %c SET, UNTIL THE NEXT SONG", 'A' + (k & 7)); return 1;
    case DC_W_H_GONE:  snprintf(o, n, "HOT CUE %c DELETED ON DECK 3 ONLY", 'A' + (k & 7)); return 1;
    case DC_W_H_BEATS: snprintf(o, n, "NO BEATS READ: NO LOOP, NO BEAT JUMP"); return 1;
    case DC_W_H_RANGE: snprintf(o, n, "THAT POINT IS OUTSIDE THE SONG"); return 1;
    case DC_W_H_NOT:   snprintf(o, n, "NOT NOW: THE LOOP CONTINUES"); return 1;
    default: return 0;
    }
}
