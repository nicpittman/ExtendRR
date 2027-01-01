/* dc_room.c -- ExtendRR, deck C: the player's decks as deck C sees them: do they play, where in the bar, how loud. See dc_song.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Reads only. The place in the beats as src/mods/practice and src/mods/launch read it: the position the audio engine works
 * from, on the grid the player itself uses. Two things on top, measured in the real program in the emulator: that position is
 * the block that comes next, and with Master Tempo on its sound comes 11.8 frames later for each per cent of tempo.
 */
#include "../../core/xrr.h"
#include "../../platform/awake.h"
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../../platform/stockui.h"
#include "../keep/decksong.h"
#include "../../ask/playerset.h"
#include "../tempo/tempo.h"
#include "dc_song.h"
#pragma weak xrr_player_setting
#pragma weak xrr_tempo_range
enum { QUANT_ID = 98, QUANT_FROM = 48 };         /* 1/8, 1/4, 1/2, 1 beat */
enum { LOCK_ID = 96, LOCK_ON = 17, LEVEL_ID = 101, CURVE_ID = 128, CURVE_ISOLATOR = 161 };             /* as ../menu/playerset.c has them */

typedef long  (*fn_pe_ch)(void *pe, int ch);
typedef void *(*fn_pl_ptr)(void *pl);

int dc_room_known(void)
{
    static const uint32_t C[][2] = { { A_PE_GETPOS, PE_GET_W0 }, { A_PE_GETPOS + 4, PE_GET_W1 }, { A_PE_ISPLAY, PE_GET_W0 }, { A_PE_ISPLAY + 4, PE_GET_W1 },
        { A_PL_BEATPOS, PL_BEATPOS_W0 }, { A_PL_BEATPOS + 4, PL_BEATPOS_W1 }, PHONES_CODE };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) { uint32_t w = 0; if (rrp_peek_word(C[i][0], &w) || w != C[i][1]) { xrr_log("DECKC refused: 0x%x is not the known code (0x%x)", (unsigned)C[i][0], (unsigned)w); return 0; } }
    return 1;
}
static uint32_t engine(void) { uint32_t e = 0; return rrp_peek_word(PE_CELL, &e) ? 0 : e; }
void dc_room_get(int d, struct dc_room *o)
{
    uint32_t pe = engine(), st = 0, id = 0; int kind = 0, unit = 0, gone; unsigned raw = 0; struct rrp_mix m; struct rrp_tempo t;
    memset(o, 0, sizeof *o);
    if (!deck_song_now(d, &st, &kind, &id, &gone) && st == RRP_DECK_LOADED) { o->loaded = 1; o->song = rrp_song_key(kind, id); o->itself = (uint8_t)rrp_load_by_itself(d, kind, id); }
    o->level = rrp_deck_mix(d, &m) ? 256 : m.level;              /* not to be read: then it counts as up, so nobody takes its place */
    if (!pe) return;
    o->plays = (CALL(fn_pe_ch, A_PE_ISPLAY)((void *)(uintptr_t)pe, d) & 0xff) != 0;
    if (o->loaded && rrp_deck_bpm(d, &raw, &unit) > 0) o->bpm = raw * (unit == 10 ? 10u : 1u);
    if (!rrp_deck_tempo(d, &t) && t.own && t.bpm) { o->tempo = (int32_t)(((int64_t)t.bpm - t.own) * 100000 / t.own); o->mt = t.master_tempo; o->range = xrr_tempo_range ? (uint8_t)xrr_tempo_range(t.range) : t.range; }
}
struct ref { uint32_t beats; struct bm_grid g; };
static int beat(void *c, uint32_t i, struct bm_beat *o) { return rrp_peek(((struct ref *)c)->beats + 8 * i, o, 8); }
static int grid_of(int d, uint32_t w[6])
{
    uint32_t e = engine(), b = 0, pl = 0, vt = 0;
    if (!e || rrp_peek_word(e + PE_PLAYERS, &b) || !b || rrp_peek_word(b + 4 * (uint32_t)d, &pl) || !pl || rrp_peek_word(pl, &vt) || vt != PLE_VTBL) return -1;
    uint32_t bp = (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)((void *)(uintptr_t)pl);
    return bp && !rrp_peek(bp, w, 24) && w[0] && w[BP_BEATS / 4] && w[BP_BEATS / 4 + 1] > w[BP_BEATS / 4] && (w[BP_BEATS / 4 + 1] - w[BP_BEATS / 4]) % 8 == 0 ? 0 : -1;
}
int dc_room_beat(int d, int32_t mt_tempo, int64_t *q16, uint32_t *bar)
{
    static struct ref r[2];              /* one caller: the thread that keeps deck C in time */
    uint32_t w[6], n, pe = engine();
    if (grid_of(d, w)) { r[d].beats = 0; return -1; }
    n = (w[BP_BEATS / 4 + 1] - w[BP_BEATS / 4]) / 8;
    if (r[d].beats != w[BP_BEATS / 4] || r[d].g.n != n || r[d].g.offset_ms != (int32_t)w[BP_OFFSET / 4]) {
        r[d].beats = w[BP_BEATS / 4];
        r[d].g = (struct bm_grid){ .read = beat, .ctx = &r[d], .n = n, .offset_ms = (int32_t)w[BP_OFFSET / 4] };
    }
    int32_t pos = (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)((void *)(uintptr_t)pe, d);
    return bm_grid_at(&r[d].g, pos - (int32_t)((int64_t)TSM_MT_LATE * mt_tempo / 100000), q16, bar);
}
int32_t dc_room_offset(int d) { uint32_t w[6]; return grid_of(d, w) ? 0 : (int32_t)w[BP_OFFSET / 4]; }
int dc_phones(int *mixing, int *level)
{
    uint32_t me = 0, ph = 0; float v[2];
    if (rrp_peek_word(A_ME_SINGLETON, &me) || !me || rrp_peek_word(me + ME_PHONES, &ph) || !ph || rrp_peek(ph + PHONES_MIXING, v, sizeof v)) return -1;
    if (!(v[0] >= 0 && v[0] <= 1.01f && v[1] >= 0 && v[1] <= 8)) return -1;
    *mixing = (int)(v[0] * 1000); *level = (int)(v[1] * 1000);
    return 0;
}
int dc_stock_wave(int *head, int *zoom_q8)       /* as ../bars/bars.c reads them */
{
    uint32_t w = 0, own = 0, rec = 0; float z = 0;
    if (rrp_peek_word(BARS_HEAD, &w) || (w & 0xfffff000u) != BARS_HEAD_W) return 0;
    unsigned turn = (w >> 8 & 15) * 2, low = w & 255; *head = (int)(turn ? low >> turn | low << (32 - turn) : low);
    for (uint32_t d = 0; d < 2; d++) {           /* both have the same scale; a deck without a song has none */
        uint32_t st = WV_ST + d * 32;
        if (rrp_peek_word(st + 4, &own) || !own || rrp_peek_word(own, &rec) || !rec || rrp_peek(st + BARS_ZOOM, &z, 4) || !(z > 0.05f && z < 64)) continue;
        *zoom_q8 = (int)(z * 256.f + 0.5f); return 1;
    }
    return 0;
}
static uint32_t channel(int d)                   /* of the mixer, 0 = not to be read */
{
    uint32_t me = 0, mo = 0, list = 0, ch = 0, w = 0;
    if (rrp_peek_word(A_ME_SINGLETON, &me) || !me || rrp_peek_word(me + ME_MASTER, &mo) || !mo || rrp_peek_word(mo + MO_CHANNELS, &list) || !list || rrp_peek_word(list + 4 * (uint32_t)d, &ch) || !ch) return 0;
    return rrp_peek_word(ch, &w) || w != MIXCH_VPTR || rrp_peek_word(ch + IC_NUMBER, &w) || w != (uint32_t)d ? 0 : ch;
}
int dc_room_cue(int d) { return rrp_deck_phones(d); }
int dc_room_knobs(int d, int low, int high)
{
    uint32_t ch = channel(d); float trim = 0.5f; struct rrp_mix m; int far = 0;
    if (!ch || rrp_peek(ch + IC_TRIM, &trim, 4) || rrp_deck_mix(d, &m)) return 0;
    if (low <= -100 && m.low > 12) return 1;
    int is[3] = { m.low, m.mid, m.high }, want[3] = { low <= -100 ? 0 : low ? -1 : 128, 128, high <= -100 ? 0 : high ? -1 : 128 };         /* -1: turned by hand on deck C, not to be compared */
    for (int i = 0; i < 3; i++) far |= want[i] >= 0 && (is[i] - want[i] > 12 || want[i] - is[i] > 12);
    return far || trim < 0.45f || trim > 0.55f ? 2 : 0;
}
int dc_room_master(void)
{
    struct rrp_status s; int m = -1;
    for (int d = 0; d < 2; d++) if (!rrp_deck_status(d, &s) && s.master) m = d;
    return m;
}
int dc_room_isolator(void) { int v = 0; return xrr_player_setting && xrr_player_setting(CURVE_ID, &v) == 1 && v == CURVE_ISOLATOR; }
int dc_room_lock(void) { int v = 0; return xrr_player_setting && xrr_player_setting(LOCK_ID, &v) == 1 && v == LOCK_ON; }
int dc_room_cuelevel(void)
{
    int v = 0;
    return xrr_player_setting && xrr_player_setting(LEVEL_ID, &v) == 1 && v <= -36 && v >= -78 ? v : DC_ACUE_MEMORY;
}
int dc_room_autocue(void)
{
    int on = 0;
    return !xrr_player_setting || xrr_player_setting(AC_SET_ID, &on) != 1 || !on ? DC_ACUE_OFF : dc_room_cuelevel();
}
/* The screen saver and the auto standby count from the last key and do not know deck 3 (../../platform/awake.h). The third one, our own Auto
 * screen off, asks xrr_deckc_plays by itself */
void dc_room_awake(void)
{
    static int said = -1; const int did = rrp_awake_anew(RRP_SAVER | RRP_STANDBY);
    if (did != said) { said = did; xrr_log("DECKC plays: the screen saver%s and the standby%s count anew", did & RRP_SAVER ? "" : " (does not run)", did & RRP_STANDBY ? "" : " (does not run)"); }
}
int dc_room_snap(int d)
{
    static const uint8_t E[] = { 1, 2, 4, 8 }; struct rrp_status s; int v = 0;
    if (rrp_deck_status(d, &s) || !s.quantize) return 0;
    return xrr_player_setting && xrr_player_setting(QUANT_ID, &v) == 1 && v >= QUANT_FROM && v < QUANT_FROM + 4 ? E[v - QUANT_FROM] : 8;
}
int dc_room_active(void) { return rrp_stock_active_deck(); }
int dc_room_cross(int *thru)
{
    uint32_t me = 0, mo = 0, list = 0, ch[2], w[2]; float at;
    *thru = 0;
    if (rrp_peek_word(A_ME_SINGLETON, &me) || !me || rrp_peek_word(me + ME_MASTER, &mo) || !mo || rrp_peek(mo + MO_XFADER, &at, 4) || !(at >= 0 && at <= 1.01f)) return -1;
    if (rrp_peek_word(mo + MO_CHANNELS, &list) || !list || rrp_peek(list, ch, 8)) return -1;
    for (int d = 0; d < 2; d++) {
        if (!ch[d] || rrp_peek_word(ch[d], &w[0]) || w[0] != MIXCH_VPTR || rrp_peek_word(ch[d] + IC_NUMBER, &w[0]) || w[0] != (uint32_t)d || rrp_peek_word(ch[d] + IC_XF_SIDE, &w[1])) return -1;
        if (w[1] == 1 || w[1] == 2) return 0;
    }
    *thru = 1;
    return at > 1 ? 1000 : (int)(at * 1000.f + 0.5f);
}
