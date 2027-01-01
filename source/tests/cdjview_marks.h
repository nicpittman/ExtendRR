/* cdjview_marks.h -- ExtendRR, part of cdjview_test.c: the cues on the whole song, in every layout with two decks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "cue_marks.h"
static void test_marks(void)
{
    static struct cdjv_cue q[8]; int col[8], bad = 0, same = 1, tri = 1;
    for (int l = 0; l < 4; l++) {
        const struct cdjv_rect o = AT[l].over; const struct mk_strip t = { o, l == CDJV_VERTICAL ? -1 : 0, l == CDJV_VERTICAL ? o.x + 21 : o.y + 21, l == CDJV_VERTICAL ? o.x + o.w - 11 : o.y + o.h - 11 }; const int w = mk_long(&t);
        for (int which = 0; mk_try(w, which, col); which++) for (int at = 0; at < 4; at++) {          /* at the beginning, inside, at the end (all of it played), on a cue */
            char what[60]; quiet(l, 40000); struct cdjv_deck *k = &g_s.deck[0]; const uint32_t len = (uint32_t)((uint64_t)k->total_ms * 441 / 10); snprintf(what, sizeof what, "%s, cues %d, place %d", LAYN[l], which, at);
            mk_cues(k, q, &t, col, 8); int pos = at == 3 ? col[2] : (int[]){ 0, w / 2, w - 1 }[at]; k->pos_smp = (uint32_t)(((uint64_t)pos * len + (unsigned)w - 1) / (unsigned)w);
            memset(&g_inc, 0, sizeof g_inc); same &= steps_same(); bad += mk_wrong(g_full.px, &t, col, 8, pos, what);
            for (int i = 0; i < 12; i++) { k->pos_smp += len / (unsigned)w * (i == 6 ? 9u : 1u) / 2; if (k->pos_smp >= len) k->pos_smp = len - 1; same &= steps_same(); }          /* it goes past them */
        }
        quiet(l, 40000); struct cdjv_deck *k = &g_s.deck[0]; const uint32_t len = (uint32_t)((uint64_t)k->total_ms * 441 / 10); k->have |= CDJV_CUE | CDJV_MEM; full(&g_s, &g_full, 0); int m0 = mk_count(g_full.px, &o, T_MEM), c0 = mk_count(g_full.px, &o, T_CUE);
        for (int i = 0; i < 3; i++) {          /* a memory cue and the CUE point, at both ends and inside: a whole triangle each */
            memset(q, 0, 2 * sizeof *q); q[0].kind = CDJV_CUE_MEMORY; q[1].kind = CDJV_CUE_POINT; q[0].smp = q[1].smp = (uint32_t[]){ 0, len / 3, len - 1 }[i]; k->cues = q; k->ncues = 2; full(&g_s, &g_full, 0);
            int m = mk_count(g_full.px, &o, T_MEM) - m0, c = mk_count(g_full.px, &o, T_CUE) - c0; if (m < 32 || c < 32) { tri = 0; printf("    %s, place %d: memory cue %d px, CUE %d px\n", LAYN[l], i, m, c); }
        }
    }
    /* Automix's flag goes over the cues' lines: its word stays whole, wherever a cue is under it */
    int flag = 1; for (int l = 0; l < 4; l++) for (int by = 0; by < 40; by += 3) {
        const struct cdjv_rect o = AT[l].over; const struct mk_strip t = { o, l == CDJV_VERTICAL ? -1 : 0, 0, 0 }; const int w = mk_long(&t); quiet(l, 40000); struct cdjv_deck *k = &g_s.deck[0]; const uint32_t len = (uint32_t)((uint64_t)k->total_ms * 441 / 10);
        k->pos_smp = len / 10; strcpy(k->plan, "MIX"); k->plan_smp = (uint32_t)((uint64_t)len * (unsigned)(w / 2) / (unsigned)w); mk_cues(k, q, &t, (int[]){ w / 2 + (l == CDJV_VERTICAL ? 20 - by : by - 4) }, 1); full(&g_s, &g_full, 0);
        if (texts("MIX", T_CHIP, o.x, o.y, o.x + o.w, o.y + o.h) != 1) { flag = 0; printf("    %s, a cue %d columns beside the plan: MIX is not whole\n", LAYN[l], by); }
    }
    /* the setting: LARGE, SMALL, OFF, changed while it plays */
    int small = 1, off = 1, large = 1; for (int l = 0; l < 4; l++) {
        static uint16_t one[CDJV_W * CDJV_H], none[CDJV_W * CDJV_H]; const struct cdjv_rect o = AT[l].over; const struct mk_strip t = { o, l == CDJV_VERTICAL ? -1 : 0, l == CDJV_VERTICAL ? o.x + 21 : o.y + 21, l == CDJV_VERTICAL ? o.x + o.w - 11 : o.y + o.h - 11 }; const int w = mk_long(&t); int at[4] = { w / 5, w / 3, w / 2 + 20, w - 40 };
        quiet(l, 40000); struct cdjv_deck *k = &g_s.deck[0]; memset(&g_inc, 0, sizeof g_inc); steps_same(); memcpy(none, g_full.px, sizeof none); mk_cues(k, q, &t, at, 4); large &= steps_same(); memcpy(one, g_full.px, sizeof one);
        g_s.cue_marks = CDJV_CUES_SMALL; small &= steps_same() && !mk_small_wrong(g_full.px, &t, at, 4, LAYN[l]) && !mk_beside(one, g_full.px, &o); g_s.cue_marks = CDJV_CUES_OFF; off &= steps_same() && !mk_beside(one, g_full.px, &o);
        for (int y = o.y; y < o.y + o.h; y++) off &= !memcmp(g_full.px + y * CDJV_W + o.x, none + y * CDJV_W + o.x, (size_t)o.w * 2); g_s.cue_marks = CDJV_CUES_LARGE; large &= steps_same() && !memcmp(one, g_full.px, sizeof one);
    }
    check(small, "Cue marks SMALL: a thin line in each cue's column and a small mark of its colour, no letter; nothing but the whole song changes"); check(off, "Cue marks OFF: the whole song as without a cue, the large waveform keeps its cues"); check(large, "Cue marks LARGE again: the picture from before");
    check(flag, "Automix's flag there is whole, with a hot cue's line under it as well");
    check(!bad, "the whole song: all eight hot cues have their letter, whole, in order and in the box, and their line in its very column, apart or close together, at the beginning and at the very end, played or not");
    check(same, "and the playhead that goes past them leaves them whole"); check(tri, "a memory cue and the CUE point are a whole triangle each there, also at both ends");
}
