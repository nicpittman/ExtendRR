/* gro_rhythm.c -- ExtendRR: the groovebox: the rhythms. See gro_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One letter for each 16th: from which ENERGY on it sounds. The first ones are also the loudest, so more ENERGY adds what is
 * around the beat and never moves it. 16 letters = one bar, 32 = two.
 */
#include <string.h>
#include "gro_int.h"

static const struct { const char *name, *line[GRO_SOUNDS]; int swing; } R[GRO_RHYTHMS] = {      /* swing: of a 16th, x 100 */
    [GRO_R_HOUSE] = { "HOUSE", {
        [GRO_HAT]    = "2313231323132313",
        [GRO_OPEN]   = "..4...4...4...4.",
        [GRO_CLAP]   = "....1..4....1...",
        [GRO_SHAKER] = "1323132313231323",
        [GRO_TICK]   = "...1..2...1..3..",
        [GRO_KICK]   = "1...1...1...1.4." }, 12 },
    [GRO_R_MINIMAL] = { "MINIMAL", {
        [GRO_HAT]    = "..1..31...1..31.",
        [GRO_OPEN]   = "......4.......3.",
        [GRO_CLAP]   = "....1.......1..4",
        [GRO_SHAKER] = "..2.1.2...2.1.23",
        [GRO_TICK]   = "1..1..2...1..2.3",
        [GRO_KICK]   = "1...1...1...1..." }, 8 },
    [GRO_R_SHUFFLE] = { "SHUFFLE", {
        [GRO_HAT]    = "..1..31...1...1...1...13..1..31.",
        [GRO_OPEN]   = "......4.......4.......4.......4.",
        [GRO_CLAP]   = "....1.......1.......1..3....1..4",
        [GRO_SHAKER] = "2.132.132.132.132.132.132.132.13",
        [GRO_TICK]   = ".......1..2............1.1....3.",
        [GRO_KICK]   = "1.........1.....1......3..1....." }, 33 },
    [GRO_R_TECHNO] = { "TECHNO", {
        [GRO_HAT]    = "2313231323132313",
        [GRO_OPEN]   = "..2...2...2...2.",
        [GRO_CLAP]   = "....2.......1..4",
        [GRO_SHAKER] = "1313131313131313",
        [GRO_TICK]   = "1..1..1..1..1.2.",
        [GRO_KICK]   = "1...1...1...1..." }, 0 },
    [GRO_R_GARAGE] = { "GARAGE", {
        [GRO_HAT]    = "2.1.2.132.1.2.13",
        [GRO_OPEN]   = "......2.......3.",
        [GRO_CLAP]   = "....1.......1.....4.1.......1..3",
        [GRO_SHAKER] = "2131213121312131",
        [GRO_TICK]   = "...1..2..1....2....1..2..1.3..2.",
        [GRO_KICK]   = "1.........1..3..1......2..1....." }, 28 },
    [GRO_R_BREAKS] = { "BREAKS", {
        [GRO_HAT]    = "1.2.1.231.2.1.23",
        [GRO_OPEN]   = "..............2.......3.......2.",
        [GRO_CLAP]   = "....1..3.2..1.......1..3.2..1..4",
        [GRO_SHAKER] = "1323132313231323",
        [GRO_TICK]   = "..2....1..2....3..2....1..3..1..",
        [GRO_KICK]   = "1.1.......1.....1.1....3..11...." }, 10 },
};
const char *gro_rhythm_name(int r) { return r >= 0 && r < GRO_RHYTHMS ? R[r].name : "-"; }
int gro_rhythm_rank(int r, int sound, int step)
{
    const char *l = R[r].line[sound]; char c = l[step & (l[16] ? 31 : 15)];
    return c == '.' ? 0 : c - '0';
}
int64_t gro_rhythm_swing(int r) { return GRO_STEP * R[r].swing / 100; }
int gro_dub(int step) { return "1..1..1...1..1.."[step & 15] == '1'; }
