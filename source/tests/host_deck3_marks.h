/* host_deck3_marks.h -- ExtendRR, part of host_deck3_test.c: the cues on the whole song with three decks (dc_three.c), in every layout that has one.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "cue_marks.h"
static struct mk_strip mk_deck(int lay, int d, int meter)          /* with hot cues; as place_of() has them */
{
    if (lay == CDJV_VERTICAL) { const int x = 1 + d * 268; return (struct mk_strip){ { (int16_t)x, 66, 77, (int16_t)(meter ? 265 : 280) }, -1, x + 21, x + 66 }; }
    const struct cdjv_rect r = lay == CDJV_STACKED ? (struct cdjv_rect){ 52, (int16_t)(d * 145 + 102), (int16_t)(meter ? 544 : 644), 40 } : lay == CDJV_DOUBLE ? (struct cdjv_rect){ (int16_t)(1 + d * 268), 359, 262, 40 } : (struct cdjv_rect){ 4, 171, 744, 41 };
    return (struct mk_strip){ r, 0, r.y + 17, r.y + r.h - 8 };
}
static void marks3(int from, int to_)                /* which of the four layouts: two tests of their own, because this is most of the work (host_deck3marks_test.c) */
{
    static const char *const NAME[] = { "STACKED", "DOUBLE", "SINGLE", "VERTICAL" }; static const uint8_t LAY[] = { CDJV_STACKED, CDJV_DOUBLE, CDJV_SINGLE, CDJV_VERTICAL }; static struct cdjv_cue q[8]; static uint16_t was[PX]; int col[8];
    for (int l = from; l < to_; l++) for (int meter = 0; meter < 2; meter++) {
        int bad = 0, ok = 1, still = 1, tri = 1, loop = 1; uint32_t most = 0;
        for (int d = 0; d < 3; d++) {
            const struct mk_strip t = mk_deck(LAY[l], d, meter); const int w = mk_long(&t), tall = t.side ? t.r.w : t.r.h; struct cdjv_deck *k = d < 2 ? &s.deck[d] : &three;
            for (int which = 0; mk_try(w, which, col); which++) for (int at = 0; at < 3; at++) {
                char what[60]; stage(); s.layout = LAY[l]; if (meter) s.extra |= CDJV_X_METER; to((int[]){ 2000, 30000, 57000 }[at]); mk_cues(k, q, &t, col, 8); memset(a.priv, 0, sizeof a.priv); snprintf(what, sizeof what, "%s, deck %d, cues %d, place %d", NAME[l], d + 1, which, at);
                ok &= same(d, what, NAME[l]); bad += mk_wrong(a.px, &t, col, 8, (int)((uint64_t)k->pos_smp * (unsigned)w / ((uint64_t)k->total_ms * 441 / 10)), what);
                for (int i = 1; i < 20; i++) {          /* it runs, and only the playhead's place is drawn */
                    to((int[]){ 2000, 30000, 57000 }[at] + i * 50); ok &= same(d, "it runs past them", NAME[l]);
                    for (uint32_t j = 0; j < a.nrects; j++) { const struct cdjv_rect *r = &a.rect[j]; if (r->x >= t.r.x && r->y >= t.r.y && r->x + r->w <= t.r.x + t.r.w && r->y + r->h <= t.r.y + t.r.h && (uint32_t)r->w * (uint32_t)r->h > most) most = (uint32_t)r->w * (uint32_t)r->h; }
                }
                ok &= most <= (uint32_t)(12 * tall);
            }
            /* the first hot cue of a song, set while it plays, behind the window of the large waveform: the letter comes, and nothing else on the screen moves */
            stage(); s.layout = LAY[l]; if (meter) s.extra |= CDJV_X_METER; to(40000); memset(a.priv, 0, sizeof a.priv); for (int i = 0; i < 4; i++) three_draw(&s, &three, &desk, d, &a);
            memcpy(was, a.px, sizeof was);
            mk_cues(k, q, &t, (int[]){ w / 8 }, 1); ok &= same(d, "the first hot cue", NAME[l]); int in = 0, out = 0;
            for (int i = 0; i < PX; i++) if (a.px[i] != was[i]) { int x = i % CDJV_W, y = i / CDJV_W; if (x >= t.r.x && x < t.r.x + t.r.w && y >= t.r.y && y < t.r.y + t.r.h) in++; else out++; }
            still &= in > 100 && !out; if (out) printf("    %s, deck %d: %d px beside it\n", NAME[l], d + 1, out);
            k->ncues = 0; ok &= same(d, "and gone again", NAME[l]); still &= !differ(a.px, was);
            memset(q, 0, 2 * sizeof *q); q[0].kind = CDJV_CUE_MEMORY; q[1].kind = CDJV_CUE_POINT; q[0].smp = q[1].smp = 441000; k->ncues = 2; k->have |= CDJV_CUE | CDJV_MEM; ok &= same(d, "memory cue, CUE", NAME[l]);
            tri &= mk_count(a.px, &t.r, T_MEM) - mk_count(was, &t.r, T_MEM) >= 32 && mk_count(a.px, &t.r, T_CUE) - mk_count(was, &t.r, T_CUE) >= 30;
            k->have |= CDJV_LOOP | CDJV_LOOP_PTS | CDJV_LOOP_BEATS; k->loop_active = 1; k->loop_in_smp = k->pos_smp - 40000; k->loop_out_smp = k->pos_smp + 40000; k->loop_beats_x32 = 128; ok &= same(d, "a loop", NAME[l]); loop &= mk_count(a.px, &t.r, T_LOOP) >= 60;
        }
        CHECK(!bad && ok, "M1 %s%s: on each deck's whole song all eight hot cues have a letter and a line in its place, also close together, at the very end and where it was played", NAME[l], meter ? ", with the meter" : "");
        CHECK(still, "M2 %s%s: the first hot cue moves nothing but its own whole song, and a song without one is as before", NAME[l], meter ? ", with the meter" : "");
        CHECK(tri && loop, "M3 %s%s: memory cues, the CUE point and a loop that runs show there as well", NAME[l], meter ? ", with the meter" : "");
        int small = 1, off = 1, large = 1; for (int d = 0; d < 3; d++) {          /* the setting: LARGE, SMALL, OFF, changed while it plays */
            struct mk_strip t = mk_deck(LAY[l], d, meter); const int w = mk_long(&t); static uint16_t one[PX]; struct cdjv_deck *k = d < 2 ? &s.deck[d] : &three; int at[4] = { w / 5, w / 3, w / 2 + 20, w - 40 };
            stage(); s.layout = LAY[l]; if (meter) s.extra |= CDJV_X_METER; to(40000); memset(a.priv, 0, sizeof a.priv); for (int i = 0; i < 4; i++) three_draw(&s, &three, &desk, d, &a);
            memcpy(was, a.px, sizeof was); mk_cues(k, q, &t, at, 4); large &= same(d, "LARGE", NAME[l]); memcpy(one, a.px, sizeof one);
            s.cue_marks = CDJV_CUES_SMALL; small &= same(d, "SMALL", NAME[l]) && !mk_small_wrong(a.px, &t, at, 4, NAME[l]) && !mk_beside(one, a.px, &t.r); s.cue_marks = CDJV_CUES_OFF; off &= same(d, "OFF", NAME[l]) && !mk_beside(one, a.px, &t.r);
            for (int y = t.r.y; y < t.r.y + t.r.h; y++) off &= !memcmp(a.px + y * CDJV_W + t.r.x, was + y * CDJV_W + t.r.x, (size_t)t.r.w * 2); s.cue_marks = CDJV_CUES_LARGE; large &= same(d, "LARGE again", NAME[l]) && !differ(a.px, one);
        }
        CHECK(small && off && large, "M5 %s%s: Cue marks SMALL: a thin line and a small mark in each cue's column, no letter (%d); OFF: the whole song as without a cue (%d); LARGE again: as before (%d); the rest of the screen stays", NAME[l], meter ? ", with the meter" : "", small, off, large);
        CHECK(most && most <= 12 * 80, "M4 %s%s: while it plays only the playhead's place is drawn, at most %u px at a time", NAME[l], meter ? ", with the meter" : "", most);
    }
}
