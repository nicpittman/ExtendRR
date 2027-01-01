/* ctc_room.c -- ExtendRR: CATCH: where both decks are in their beats, and which of them the loops follow. See ctc_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Reads only, as smp_beat.c and the groovebox (groove/gro_room.c): the beats around the place where a song is become a straight line for the
 * sound thread, which asks for the place itself in every block. With Master Tempo on the sound comes TSM_MT_LATE later for each 100 %.
 *
 * WHOM THE LOOPS FOLLOW: a deck that plays, has beats and is heard. Both are: the MASTER. None is (its fader is down): the loops go on by
 * themselves at the tempo they have, so a song that is being tried in the headphones does not pull them about.
 * THEIR LOWS (catch_lows = auto): one bass at a time. While a deck is heard with its LOW knob up the loops have none; is the fader down or
 * LOW turned out, they have their own.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../../ask/beatgrid.h"
#include "smp_int.h"
#include "ctc_int.h"

#define SLOW     4                        /* looks, 0.1 s: for what changes slowly */
#define HEARD    12                       /* of 256: the channel is open */
#define BASS_ON  72                       /* the song is loud enough for its bass to count; and when it no longer is */
#define BASS_OFF 40
#define LOW_ON   70                       /* the LOW knob, 0..255, 128 = middle */
#define LOW_OFF  44
typedef long  (*fn_pe_ch)(void *pe, int ch);
typedef void *(*fn_pl_ptr)(void *pl);
extern int ctc_lows_mode(void);           /* catch.c: 0 auto, 1 cut, 2 full */

static int g_deck[2];                     /* CTC_D_ */
static int g_cut;
int ctc_room_cut(void) { return __atomic_load_n(&g_cut, __ATOMIC_RELAXED); }
int ctc_room_deck(int d) { return __atomic_load_n(&g_deck[d], __ATOMIC_RELAXED); }

struct src { uint32_t beats; struct bm_grid g; };
static int beat_read(void *ctx, uint32_t i, struct bm_beat *out) { return rrp_peek(((struct src *)ctx)->beats + 8 * i, out, 8); }
static int grid_of(uint32_t e, int d, uint32_t w[6])
{
    uint32_t b = 0, pl = 0, vt = 0;
    if (rrp_peek_word(e + PE_PLAYERS, &b) || !b || rrp_peek_word(b + 4 * (uint32_t)d, &pl) || !pl || rrp_peek_word(pl, &vt) || vt != PLE_VTBL) return -1;
    uint32_t bp = (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)((void *)(uintptr_t)pl);
    return bp && !rrp_peek(bp, w, 24) && w[0] && w[BP_BEATS / 4] && w[BP_BEATS / 4 + 1] > w[BP_BEATS / 4] && (w[BP_BEATS / 4 + 1] - w[BP_BEATS / 4]) % 8 == 0 ? 0 : -1;
}
/* 0 = there are beats here */
static int line_of(uint32_t e, int d, struct ctc_line *l)
{
    static struct src s[2]; uint32_t w[6], n, bar = 0; int64_t q = 0;
    if (grid_of(e, d, w)) { s[d].beats = 0; return -1; }
    n = (w[BP_BEATS / 4 + 1] - w[BP_BEATS / 4]) / 8;
    if (s[d].beats != w[BP_BEATS / 4] || s[d].g.n != n || s[d].g.offset_ms != (int32_t)w[BP_OFFSET / 4]) {
        s[d].beats = w[BP_BEATS / 4];
        s[d].g = (struct bm_grid){ .read = beat_read, .ctx = &s[d], .n = n, .offset_ms = (int32_t)w[BP_OFFSET / 4] };
    }
    struct bm_grid *g = &s[d].g;
    if (bm_grid_at(g, (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)((void *)(uintptr_t)e, d), &q, &bar) || g->a.bar - 1u > 3 || g->b.ms <= g->a.ms) return -1;
    l->pos = ((double)g->a.ms + g->offset_ms) * 44.1;
    l->beat = (double)(g->i + ((g->a.bar - 1u) + 4 - g->i % 4) % 4);      /* a bar's first beat is a multiple of 4 */
    l->each = 1 / ((g->b.ms - g->a.ms) * 44.1);
    return 0;
}

float ctc_room_level(int d)
{
    uint32_t me = 0, mo = 0, list = 0, ch = 0, w = 0; float trim = 0.5f, mid = 0, now = 0;
    if (rrp_peek_word(A_ME_SINGLETON, &me) || !me || rrp_peek_word(me + ME_MASTER, &mo) || !mo || rrp_peek_word(mo + MO_CHANNELS, &list) || !list || rrp_peek_word(list + 4 * (uint32_t)d, &ch) || !ch
        || rrp_peek_word(ch, &w) || w != MIXCH_VPTR || rrp_peek_word(ch + IC_NUMBER, &w) || w != (uint32_t)d || rrp_peek(ch + IC_TRIM, &trim, 4) || !(trim >= 0 && trim <= 1)) return STRIP_GAIN;
    if (rrp_peek_word(A_TRIM_CURVE + 127 * 4, &w) || w != TRIM_CURVE_G127 || rrp_peek_word(A_TRIM_CURVE + 255 * 4, &w) || w != TRIM_CURVE_G255) return STRIP_GAIN;
    unsigned i = (unsigned)((0.5f + trim * 1023) * 0.25f); if (i > 255) i = 255;
    if (rrp_peek(A_TRIM_CURVE + 127 * 4, &mid, 4) || rrp_peek(A_TRIM_CURVE + 4 * i, &now, 4) || !(now >= 0 && now <= 1)) return STRIP_GAIN;
    now = STRIP_GAIN * now / mid;
    return now < STRIP_GAIN / 8 ? STRIP_GAIN / 8 : now;      /* TRIM all the way down: still something */
}

void ctc_room_look(void)
{
    static struct rrp_tempo t[2]; static struct rrp_mix m[2]; static int known[2], master = -1, ref = -1, bass[2]; static unsigned n;
    struct ctc_room r; uint32_t e = 0; int plays[2] = { 0, 0 }, can[2] = { 0, 0 };
    memset(&r, 0, sizeof r);
    if (rrp_peek_word(PE_CELL, &e)) e = 0;
    if (n++ % SLOW == 0) {
        static struct rrp_status st; master = -1;
        for (int d = 0; d < 2; d++) {
            known[d] = !rrp_deck_tempo(d, &t[d]) && t[d].own && t[d].bpm;
            if (!rrp_deck_status(d, &st) && st.master) master = d;
            if (rrp_deck_mix(d, &m[d])) m[d] = (struct rrp_mix){ .level = 256, .low = 128 };      /* cannot be read: then it counts as heard */
        }
    }
    for (int d = 0; e && d < 2; d++) {
        struct ctc_line *l = &r.l[d];
        plays[d] = (CALL(fn_pe_ch, A_PE_ISPLAY)((void *)(uintptr_t)e, d) & 0xff) != 0;
        l->engine = e; l->ok = !line_of(e, d, l) && known[d];
        l->speed = known[d] ? (double)t[d].bpm / t[d].own : 1;
        l->rate = known[d] ? t[d].bpm / (100.0 * 60 * 44100) : 0;
        l->late = known[d] && t[d].master_tempo ? TSM_MT_LATE * (l->speed - 1) : 0;
        can[d] = plays[d] && l->ok && m[d].level > HEARD;
        __atomic_store_n(&g_deck[d], !plays[d] ? CTC_D_STANDS : l->ok ? CTC_D_PLAYS : CTC_D_NO_GRID, __ATOMIC_RELAXED);
    }
    if (can[0] && can[1]) ref = master >= 0 ? master : ref >= 0 ? ref : 0;
    else ref = can[0] ? 0 : can[1] ? 1 : -1;
    for (int d = 0; d < 2; d++) bass[d] = plays[d] && m[d].level > (bass[d] ? BASS_OFF : BASS_ON) && m[d].low > (bass[d] ? LOW_OFF : LOW_ON);
    int mode = ctc_lows_mode();
    r.ref = ref; r.lows = mode == 2 || (!mode && !bass[0] && !bass[1]);
    __atomic_store_n(&g_cut, !r.lows, __ATOMIC_RELAXED);
    ctc_sound_room(&r);
}
int ctc_room_known(void) { return smp_beat_ok(); }
