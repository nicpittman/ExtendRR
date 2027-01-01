/* host_ourgrid_test.c -- ExtendRR: which beat grid CDJ View gets (src/mods/cdjview/cdjfeed.c read_grid): the player's, else ours, and ours to nobody else.
 *   from source/: HOST_ONLY=1 HOST_TESTS="ourgrid" sh tools/test_host.sh
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rest of cdjfeed.c is not called, so what it needs of other modules is not here (tools/test_host.sh lets the linker pass).
 */
#ifdef __ARM_NEON
#include <arm_neon.h>                            /* before host.h: it counts in 32 bits */
#endif
#include "host.h"
#include "../src/abi/rr108.h"
static uintptr_t t_beats[8], t_bp[8]; static int t_has, t_ours;
static void *t_beatpos(void *pl) { (void)pl; return t_has ? t_bp : NULL; }
#undef A_PL_BEATPOS
#define A_PL_BEATPOS ((uintptr_t)t_beatpos)
#include "../src/mods/cdjview/cdjfeed.c"

/* the player's memory in words of 32 bits: BeatPosition at 0x1000, its beats at 0x2000 */
static unsigned t_word(uint32_t a)
{
    if (a == (uint32_t)(uintptr_t)t_bp) return t_has > 0;
    if (a == (uint32_t)(uintptr_t)t_bp + BP_OFFSET) return 0;
    if (a == (uint32_t)(uintptr_t)t_bp + BP_BEATS) return 0x2000;
    if (a == (uint32_t)(uintptr_t)t_bp + BP_BEATS + 4) return 0x2000 + (t_has > 0 ? 4 * 8 : 0);
    return 0;
}
int rrp_peek(uint32_t a, void *o, size_t n)
{
    uint32_t *w = o;
    if (a >= 0x2000 && a < 0x3000) { for (unsigned i = 0; i < 4; i++) { w[2 * i] = i % 4 + 1; w[2 * i + 1] = 500 * i + 40; } return 0; }
    w[0] = t_word(a); if (n == 8) w[1] = t_word(a + 4);         /* n: in the player's words, 4 bytes each */
    return 0;
}
int xrr_openlib_grid(int d, struct xrr_ol_grid *o) { if (t_ours > 0) *o = (struct xrr_ol_grid){ 100 + d, 468.75, 1, 2, 200000 }; return t_ours; }

int main(void)
{
    struct deck *g = &g_d[1]; struct cdjv_beat *to = NULL; uint32_t room = 0;
    t_has = 1; t_ours = 1; read_grid(g, 1, NULL); CHECK(g->nbeats == 4 && g->beats[1].ms == 540 && g->beats[1].in_bar == 2 && !g->ours.beat, "the player has a grid: that one, and ours is not asked for");
    t_has = 0; read_grid(g, 1, NULL); CHECK(!g->nbeats && g->ours.beat == 468.75 && g->ours.first == 101 && g->ours.one == 2 && g->ours.sure == 1 && g->ours.end == 200000, "it has none: ours, for that deck");
    CHECK(!copy_grid(NULL, &to, &room) && !to, "whoever asks for the player's grid (Grid check, clips, the log) gets none, not ours");
    t_ours = -1; read_grid(g, 1, NULL); CHECK(g->ours.beat == 468.75, "not now: the picture keeps it, no flicker");
    t_ours = 0; read_grid(g, 1, NULL); CHECK(!g->ours.beat && !g->nbeats, "none any more: gone");
    t_ours = 1; read_grid(g, 1, NULL); t_has = 1; read_grid(g, 1, NULL); CHECK(g->nbeats == 4 && !g->ours.beat, "the player has one after all: ours goes at once");
    free(g->beats);
    RESULT();
}
