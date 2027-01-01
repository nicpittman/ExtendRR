/* cue.c -- ExtendRR: the hot cue under a pad. Reads only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../../ask/busy.h"
#include "cue.h"

int hotcue_words(const uint32_t (*c)[2], int n, const char *tag)
{
    for (int i = 0; i < n; i++) {
        uint32_t w = 0;
        if (!rrp_peek_word(c[i][0], &w) && w == c[i][1]) continue;
        xrr_log("%s_REFUSED 0x%x holds %08x, expected %08x", tag, (unsigned)c[i][0], (unsigned)w, (unsigned)c[i][1]);
        return 0;
    }
    return 1;
}
int hotcue_known(void)
{
    static const uint32_t C[][2] = { HC_CODE };
    static int known;                            /* 1 yes, -1 no */
    if (!known) known = hotcue_words(C, (int)(sizeof C / sizeof *C), "HOTCUE") ? 1 : -1;
    return known > 0;
}
void *hotcue_player(int d)
{
    uint32_t e = 0, b = 0, end = 0, pl = 0, vt = 0;
    if (rrp_peek_word(PE_CELL, &e) || !e || rrp_peek_word(e + PE_PLAYERS, &b) || !b || rrp_peek_word(e + PE_PLAYERS + 4, &end)) return NULL;
    if (end < b + 4 * (uint32_t)(d + 1) || rrp_peek_word(b + 4 * (uint32_t)d, &pl) || !pl || rrp_peek_word(pl, &vt) || vt != PLE_VTBL) return NULL;
    return (void *)(uintptr_t)pl;
}
int hotcue_at(int d, int pad, int32_t *at)
{
    uint32_t ui, inn, mode = 9, rd = 0, vt = 0, rec = 0, s = 0; uint8_t bank = 0; int stems, byp; unsigned muted;
    uint32_t pl = (uint32_t)(uintptr_t)hotcue_player(d);
    sct_state(d, &stems, &muted, &byp);
    if (stems || !pl || rrp_deck_innards(d, &ui, &inn) || rrp_peek_word(inn + PI_PADMODE, &mode) || mode > 1 || rrp_peek(inn + PI_BANK_HOTCUE, &bank, 1)) return 0;
    int cue = pad + 1 + (bank ? 4 : 0);
    if (rrp_peek_word(pl + PLAYER_PCMREADER, &rd) || !rd || rrp_peek_word(rd, &vt) || vt != PCMR_VTBL || rrp_peek_word(rd + PCMR_CUES, &rec) || !rec) return 0;
    if (rrp_peek_word(rec + (uint32_t)cue * CUE_BYTES + CUE_START, &s) || (int32_t)s < 0) return 0;
    *at = (int32_t)s;
    return cue;
}
uint32_t hotcue_track(int d)
{
    uint32_t st = 0, id = 0; int kind = 0;
    return rrp_deck_rec(d, &st, &kind, &id) || st != RRP_DECK_LOADED ? 0 : (id ^ (uint32_t)kind << 28) | 1u << 31;
}
