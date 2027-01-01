/* fx_beat.c -- ExtendRR: see fx_beat.h.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Whose beat it is, is the player's own choice: the object that keeps the Beat FX tempo knows the deck, also for MASTER,
 * MIC and AUX. The position comes from the engine, which counts it on the sound thread itself.
 */
#include <stddef.h>
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "fx_beat.h"
#include "fx_grid.h"

typedef long  (*fn_pe_ch)(void *, int);
typedef void *(*fn_pl_ptr)(void *);

static struct fx_grid g_grid[2];

const char *fx_beat_check(void)
{
    static const struct { uint32_t a, w0, w1; const char *n; } C[] = {
        { A_PE_GETPOS, PE_GET_W0, PE_GET_W1, "PlayEngine::getPlayingPosition" },
        { A_PL_BEATPOS, PL_BEATPOS_W0, PL_BEATPOS_W1, "Player::getBeatPosInfo" },
        { A_BPMMGR_GET, BPMMGR_GET_W0, BPMMGR_GET_W1, "BpmManager::getInstance" },
        { A_BPMMGR_CELLS, BPMMGR_GUARD, BPMMGR_OBJ, "BpmManager's place" },
        { A_BPMMGR_X100 + 8, BPMMGR_X100_W2, BPMMGR_X100_W3, "BpmManager's tempo" },
    };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        uint32_t w[2];
        if (rrp_peek(C[i].a, w, 8) || w[0] != C[i].w0 || w[1] != C[i].w1) return C[i].n;
    }
    return NULL;
}
void fx_beat_touch(void) { memset(g_grid, 0, sizeof g_grid); }

static uint32_t player(int d)                          /* deck d's, or 0 */
{
    uint32_t e = 0, b = 0, en = 0, pl = 0, vt = 0;
    if (rrp_peek_word(PE_CELL, &e) || !e || rrp_peek_word(e + PE_PLAYERS, &b) || rrp_peek_word(e + PE_PLAYERS + 4, &en) || !b || en < b + 4u * (unsigned)(d + 1)) return 0;
    return rrp_peek_word(b + 4u * (unsigned)d, &pl) || !pl || rrp_peek_word(pl, &vt) || vt != PLE_VTBL ? 0 : pl;
}
static void read_grid(uint32_t pl, struct fx_grid_copy *c)
{
    uint32_t w[6], bp = pl ? (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)((void *)(uintptr_t)pl) : 0, a, n;
    c->n = 0; c->offset_ms = 0;
    if (!bp || rrp_peek(bp, w, sizeof w) || !w[0]) return;
    a = w[BP_BEATS / 4]; n = w[BP_BEATS / 4 + 1] - a;
    if (!a || w[BP_BEATS / 4 + 1] <= a || n % sizeof *c->b) return;
    n /= sizeof *c->b;
    if (n > FX_BEATS) n = FX_BEATS;
    for (uint32_t i = 0; i < n; i += 512) if (rrp_peek(a + i * (uint32_t)sizeof *c->b, &c->b[i], (n - i < 512 ? n - i : 512) * sizeof *c->b)) return;
    c->n = n; c->offset_ms = (int32_t)w[BP_OFFSET / 4];
}
void fx_beat_look(void)
{
    for (int d = 0; d < 2; d++) {
        struct fx_grid_copy *c = fx_grid_free(&g_grid[d]);
        if (!c) continue;
        read_grid(player(d), c);
        if (memcmp(c, fx_grid_last(&g_grid[d]), offsetof(struct fx_grid_copy, b) + c->n * sizeof *c->b)) fx_grid_say(&g_grid[d]);
    }
}

void fx_beat_now(struct fx_beat *o, float sr, int n)
{
    static int32_t was[2];
    const char *m = (const char *)(uintptr_t)BPMMGR_OBJ;
    void *pe = *(void *volatile *)(uintptr_t)PE_CELL;
    uint32_t x100 = U32(m, BPMMGR_TEMPO);
    int d = I32(m, BPMMGR_DECK);
    double at;
    o->bpm = x100 >= 2000 && x100 <= 99900 ? (float)x100 / 100.f : 120.f;           /* 120: what the player takes too when it knows none */
    o->beats = 0.; o->grid = o->bar = 0;
    fx_grid_take(&g_grid[0]); fx_grid_take(&g_grid[1]);
    if (!pe || d < 0 || d > 1) return;
    int32_t pos = (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(pe, d);
    int moves = pos != was[d];
    was[d] = pos;
    if (!moves || !fx_grid_at(&g_grid[d], pos, &at)) return;                          /* stopped, or no grid: the tempo alone */
    o->beats = at - (double)n / (double)sr * (double)o->bpm / 60.;                    /* the engine is at the end of this block */
    o->grid = 1;
}
