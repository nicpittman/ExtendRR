/* fx_bank.c -- ExtendRR: the banks of the FX page WITH DECKS (fx_bank.h): what is in them, and the way of the knob through them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The player's own first: its eight Beat FX, then the COLOR FX, its four and those of our banks. Then ours by what a DJ wants from them, not by how they are built: what changes the sound to the beat,
 * then what builds up on the left and what ends it on the right. The pairs (fx_chains) and the patterns of the effect that is on have a
 * bank while the small page has a row for them.
 */
#include "../../core/xrr.h"
#include "fx_bank.h"
#include "fx_page.h"

_Static_assert(FXT_GUEST >= FXT_END && FXT_BTN + FXB_N < FXT_NONE, "somebody else's tiles have numbers of their own");

static int rest(struct fx_bank *b, int n, int pairs, int picks, int snaps, int btn, int guest)      /* what comes after the effects, in both */
{
    static const struct fx_bank PAIRS = { "PAIRS", { FXT_N, FXT_N + 1, FXT_N + 2, FXT_N + 3, FXT_N + 4, FXT_N + FX_OWN, FXT_NONE, FXT_NONE }, 0 };
    if (pairs) b[n++] = PAIRS;
    if (picks > 0) { b[n] = (struct fx_bank){ .name = "PATTERN" }; for (int i = 0; i < FXB_N; i++) b[n].cell[i] = (uint8_t)(i < picks && i < FXT_SETS ? FXT_SET + i : FXT_NONE); n++; }
    if (snaps) { b[n] = (struct fx_bank){ .name = "SNAPSHOTS" }; for (int i = 0; i < FXB_N; i++) b[n].cell[i] = (uint8_t)(FXT_SNAP + i); n++; }
    if (btn) { b[n] = (struct fx_bank){ .name = "BUTTONS" }; for (int i = 0; i < FXB_N; i++) b[n].cell[i] = (uint8_t)(FXT_BTN + i); n++; }
    if (guest) { b[n] = (struct fx_bank){ .name = "" }; for (int i = 0; i < FXB_N; i++) b[n].cell[i] = (uint8_t)(FXT_GUEST + i); n++; }
    return n;
}
int fx_banks(struct fx_bank *b, int more, int colors, int pairs, int picks, int snaps, int btn, int guest)
{
    static const struct fx_bank FIRST = { "BEAT FX", { 0, 1, 2, 3, 6, 8, 11, 4 }, 0 },          /* DELAY ECHO SPIRAL REVERB, TRANS ROLL FLANGER PITCH */
        /* the two that are played by hand first, TRANS GATE, FILTER, CRUSH, then the other ways out */
        FEW = { "RHYTHM + DROP", { FXT_REV_ROLL, FXT_WAY + FXW_BACKSPIN, 7, 10, 5, FXT_WAY + FXW_CUT, FXT_WAY + FXW_ECHO, FXT_OFF }, 0 }, OURS[] = {
        { "RHYTHM + SOUND", { FXT_REV_ROLL, FXT_WAY + FXW_BACKSPIN, 7, 14, 10, 5, 15, 16 }, 0 },       /* .. TRANS GATE, TREMOLO, FILTER, CRUSH, JET, VOWEL */
        { "BUILD + DROP", { 12, 13, FXT_RISER, 17, FXT_WAY + FXW_CUT, FXT_WAY + FXW_ECHO, FXT_NONE, FXT_OFF }, 0 },      /* SPACE, NOISE UP, NOISE RISER, PHONE, then the other ways out */
    };
    int n = 0;
    b[n++] = FIRST;
    if (more) b[n++] = OURS[0]; else b[n++] = FEW;
    for (int i = 0; i < colors; i += FXB_N, n++) {
        b[n] = (struct fx_bank){ .name = i ? "COLOR FX 2" : "COLOR FX" };
        for (int k = 0; k < FXB_N; k++) b[n].cell[k] = (uint8_t)(i + k < colors ? FXT_CFX + i + k : FXT_NONE);
    }
    if (more) b[n++] = OURS[1];
    return rest(b, n, pairs, picks, snaps, btn, guest);
}
int fx_banks_sides(struct fx_bank *b, int more, int colors, int pairs, int picks, int snaps, int btn, int guest)
{
    static const uint8_t RIGHT[] = { 0, 1, 2, 3, 6, 8, 11, 4, FXT_REV_ROLL, FXT_WAY + FXW_BACKSPIN, 7, 14, 10, 5, 15, 16, 12, 13, FXT_RISER, 17 },      /* the player's eight, then ours as above */
        FEW[] = { 0, 1, 2, 3, 6, 8, 11, 4, FXT_REV_ROLL, FXT_WAY + FXW_BACKSPIN, 7, 10, 5 }, ENDS[] = { FXT_WAY + FXW_CUT, FXT_WAY + FXW_ECHO, FXT_NONE, FXT_OFF };
    static const char *const NAME[] = { "EFFECTS 1", "EFFECTS 2", "EFFECTS 3", "EFFECTS 4", "EFFECTS 5" };
    const uint8_t *right = more ? RIGHT : FEW; const int rights = more ? (int)sizeof RIGHT : (int)sizeof FEW, left = (colors + 3) / 4;
    int n = (rights + 3) / 4; if (n < left + 1) n = left + 1;      /* the ways to end an effect stand under the COLOR FX */
    for (int r = 0; r < n; r++) {
        b[r] = (struct fx_bank){ .name = r == left ? "END + BUILD" : NAME[r], .grid = 1 };
        for (int k = 0; k < 4; k++) {
            b[r].cell[k] = r < left ? (uint8_t)(4 * r + k < colors ? FXT_CFX + 4 * r + k : FXT_NONE) : r == left ? ENDS[k] : FXT_NONE;
            b[r].cell[4 + k] = 4 * r + k < rights ? right[4 * r + k] : FXT_NONE;
        }
    }
    return rest(b, n, pairs, picks, snaps, btn, guest);
}
int fx_bank_of(const struct fx_bank *b, int n, int cell, int *at)
{
    for (int i = 0; i < n * FXB_N; i++) if (cell != FXT_NONE && b[i / FXB_N].cell[i % FXB_N] == cell) { *at = i % FXB_N; return i / FXB_N; }
    return -1;
}
int fx_bank_go(const struct fx_bank *b, int n, int cur, int d, int rows, int (*can)(int cell))
{
    int at = 0, y = fx_bank_of(b, n, cur, &at);
    if (y < 0) return b[0].cell[0];
    if (!rows) {
        for (int i = y * FXB_N + at + d; i >= 0 && i < n * FXB_N; i += d) { int c = b[i / FXB_N].cell[i % FXB_N]; if (c != FXT_NONE && can(c)) return c; }
        return cur;
    }
    for (y += d; y >= 0 && y < n; y += d)                /* the same place, or the nearest one that has a tile */
        for (int k = 0; k < 2 * FXB_N; k++) {
            int i = at + (k & 1 ? -(k + 1) / 2 : k / 2);
            if (i >= 0 && i < FXB_N && b[y].cell[i] != FXT_NONE && can(b[y].cell[i])) return b[y].cell[i];
        }
    return cur;
}
