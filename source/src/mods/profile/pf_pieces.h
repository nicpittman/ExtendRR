/* pf_pieces.h -- ExtendRR: small pieces of work whose instructions were counted in the emulator (see pf_cal.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Timed on the player they turn "so many instructions", which the emulator can say about any of our code, into "so many
 * microseconds". Each works on memory of its own and touches nothing of the player's. On another processor (a test on a computer)
 * the ARM ones are plain C: the numbers mean nothing there.
 */
#ifndef XRR_PF_PIECES_H
#define XRR_PF_PIECES_H
#include <stdint.h>

#define PC_CLOCK_CYCLES 65u                      /* of a turn: 64 additions, each waits for the one before, and the loop */
#define PC_CLOCK_INSTR  66u
__attribute__((noinline)) static uint32_t pc_clock(uint32_t turns)
{
    uint32_t x = 1;
#ifdef __arm__
    __asm__ volatile("1:\n\t.rept 64\n\tadd %0, %0, #1\n\t.endr\n\tsubs %1, %1, #1\n\tbne 1b" : "+r"(x), "+r"(turns) : : "cc");
#else
    for (uint32_t i = 0; i < turns * 64; i++) __asm__ volatile("" : "+r"(x));
#endif
    return x;
}
/* One read after another, each place out of the one before, in steps of 32 byte lines and in an order the processor cannot guess:
 * the time of one read out of that much memory. 10 instructions for 8 reads */
#define PC_CHAIN_INSTR 10u
__attribute__((noinline)) static uint32_t pc_chain(const uint32_t *t, uint32_t at, uint32_t turns)
{
    while (turns--) { at = t[at]; at = t[at]; at = t[at]; at = t[at]; at = t[at]; at = t[at]; at = t[at]; at = t[at]; }
    return at;
}
/* That order: one ring through all lines (Sattolo). A part of it at a time, from the last line down: *left = how many are still to
 * do, 0 = ready. Begin with *left = 0 */
static void pc_ring(uint32_t *t, uint32_t lines, uint32_t *left, uint32_t *seed)
{
    if (!*left) { for (uint32_t i = 0; i < lines; i++) t[i * 8] = i * 8; *left = lines; *seed = 7; }
    for (uint32_t n = 0; n < 2048 && *left > 1; n++) {
        uint32_t i = --*left, s = *seed = *seed * 1664525u + 1013904223u, j = (s >> 8) % i, v = t[i * 8];
        t[i * 8] = t[j * 8]; t[j * 8] = v;
    }
    if (*left <= 1) *left = 0;
}

#endif
