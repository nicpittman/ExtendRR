/* tele_read.c -- ExtendRR: what the telemetry recorder asks the player. See tele_read.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Only from the recorder's own thread. Memory is read through rrp_peek, which cannot crash the player; the only calls
 * into it are the getters that practice.c and launch.c use as well, three loads each. A deck's place comes from the
 * engine and not from the screen's copy: that one is up to a frame old.
 */
#include "../../core/xrr.h"
#include "../../platform/peek.h"
#include "../../platform/decks.h"
#include "../browse/browse.h"
#include "../colorfx/colorfx.h"
#include "../keys/keys.h"
#include "../phrases/phrases.h"
#include "../../ask/beatgrid.h"
#include "../rrfx/rrfx.h"
#include "../setlist/history.h"
#include "../wave/wave.h"
#include "tele_read.h"

typedef long (*fn_pe_ch)(void *, int);
typedef void *(*fn_pl_ptr)(void *);

int tele_known(void)
{
    static const uint32_t C[][3] = { { A_PE_GETPOS, PE_GET_W0, PE_GET_W1 }, { A_PE_ISPLAY, PE_GET_W0, PE_GET_W1 },
                                     { A_PL_BEATPOS, PL_BEATPOS_W0, PL_BEATPOS_W1 }, MIX_CODE, TELE_CODE };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        uint32_t w[2] = { 0, 0 };
        if (!rrp_peek(C[i][0], w, 8) && w[0] == C[i][1] && w[1] == C[i][2]) continue;
        xrr_log("TELEMETRY_REFUSED the player's code at 0x%x is not stock (0x%x 0x%x)", C[i][0], w[0], w[1]);
        return 0;
    }
    return 1;
}

/* ---- the engine and its two players ---- */
static struct { void *pl; uint32_t beats, n; struct bm_grid g; int grid; } g_d[2];
static void *engine(void)
{
    uint32_t e = 0, b = 0, en = 0, vt = 0, pl[2];
    if (rrp_peek_word(PE_CELL, &e) || !e || rrp_peek_word(e + PE_PLAYERS, &b) || rrp_peek_word(e + PE_PLAYERS + 4, &en)) return NULL;
    if (!b || en < b || (en - b) / 4 < 2 || rrp_peek(b, pl, sizeof pl)) return NULL;
    for (int d = 0; d < 2; d++) {
        if (!pl[d] || rrp_peek_word(pl[d], &vt) || vt != PLE_VTBL) return NULL;
        g_d[d].pl = (void *)(uintptr_t)pl[d];
    }
    return (void *)(uintptr_t)e;
}
void tele_pos(struct tele_pos *o)
{
    static void *pe;                                   /* both stay as long as the player runs */
    memset(o, 0, sizeof *o);
    if (!pe && !(pe = engine())) return;
    long t = xrr_now_ms();
    int32_t p[2] = { (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(pe, 0), (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)(pe, 1) };
    o->ok = xrr_now_ms() - t <= 1;                     /* else something came between the two decks */
    for (int d = 0; d < 2; d++) {
        o->ms[d] = (int)((int64_t)p[d] * 10 / 441);
        o->play[d] = (CALL(fn_pe_ch, A_PE_ISPLAY)(pe, d) & 0xff) != 0;
    }
}

/* ---- the beat grid ---- */
static int beat_read(void *ctx, uint32_t i, struct bm_beat *out) { return rrp_peek(*(uint32_t *)ctx + 8 * i, out, 8); }
static int grid(int d)                                 /* 1 = the deck's song has one */
{
    uint32_t bp, w[6];
    if (!g_d[d].pl) return 0;
    bp = (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)(g_d[d].pl);
    if (!bp || rrp_peek(bp, w, sizeof w) || !w[0]) return 0;
    uint32_t b = w[BP_BEATS / 4], e = w[BP_BEATS / 4 + 1];
    if (!b || e <= b || (e - b) % 8) return 0;
    if (g_d[d].beats != b || g_d[d].g.n != (e - b) / 8 || g_d[d].g.offset_ms != (int32_t)w[BP_OFFSET / 4]) {
        g_d[d].beats = b;
        g_d[d].g = (struct bm_grid){ .read = beat_read, .ctx = &g_d[d].beats, .n = (e - b) / 8, .offset_ms = (int32_t)w[BP_OFFSET / 4] };
    }
    return 1;
}
int tele_ahead(const struct tele_pos *p, int *ahead)
{
    int64_t b[2]; uint32_t bar;
    for (int d = 0; d < 2; d++) {
        g_d[d].g.have = 0;                             /* once a second: another song's beats could lie at the same place */
        if (!grid(d) || bm_grid_at(&g_d[d].g, (int32_t)((int64_t)p->ms[d] * 441 / 10), &b[d], &bar)) return -1;
    }
    int by = (int)((b[1] - b[0]) & 0xffff);            /* of a beat, in 1/65536 */
    *ahead = ((by >= 32768 ? by - 65536 : by) * 1000) / 65536;
    return 0;
}

/* ---- decks ---- */
int tele_deck(int d, struct tele_deck *o)
{
    uint32_t state = 0, id = 0; int kind = 0, slips = 0; int32_t ms;
    struct rrp_status s = { .loop_in_ms = RRP_NO_MS }; struct rrp_tempo t = { 0 }; char path[512]; int rc;
    memset(o, 0, sizeof *o);
    if (rrp_deck_rec(d, &state, &kind, &id)) return -1;
    if (state != 18) return 0;                         /* empty, or on its way */
    /* not the known code there: that much is not known, all the rest still counts. Else it was caught in the middle of a change */
    if (((rc = rrp_deck_status(d, &s)) && rc != RRP_TR_CODE) || ((rc = rrp_deck_tempo(d, &t)) && rc != RRP_TR_CODE)) return -1;
    rrp_deck_slip(d, &slips, &ms);
    if (rrp_deck_path(d, path, sizeof path)) return -1;
    *o = (struct tele_deck){ .there = 1, .kind = kind, .id = id, .file = xrr_history_file(path), .bpm_x100 = t.bpm, .rate_x100 = s.rate_x100,
        .loop_in = s.looping ? s.loop_in_ms : RRP_NO_MS, .loop_out = s.looping ? s.loop_out_ms : RRP_NO_MS,
        .state = (s.looping ? TB_LOOP : 0) | (slips ? TB_SLIP : 0) | (s.sync ? TB_SYNC : 0) | (s.master ? TB_MASTER : 0) | (s.master_tempo ? TB_MT : 0) |
                 (s.quantize ? TB_QUANT : 0) | (s.range == 6 ? 0u : s.range == 10 ? 1u : s.range == 16 ? 2u : 3u) << TB_RANGE };
    return 0;
}
void tele_song(int d, const struct tele_deck *k, struct tc_song *s)
{
    struct xrr_phrase ph[TC_PHRASES]; struct rrp_transport tr; struct rrp_tempo t; struct bm_beat b;
    char path[512], key[16]; int kn; uint32_t seen;
    *s = (struct tc_song){ .stick = (uint8_t)(k->kind == 2 ? 1 : k->kind == 3 ? 2 : 0), .id = k->id, .file = k->file };
    if (xrr_browse_track(k->kind, k->id, s->title, s->artist, sizeof s->title)) s->title[0] = s->artist[0] = 0;
    if (!rrp_deck_path(d, path, sizeof path)) { const char *n = strrchr(path, '/'); snprintf(s->name, sizeof s->name, "%.127s", n ? n + 1 : path); }
    tc_utf8(s->title); tc_utf8(s->artist); tc_utf8(s->name);
    if (!xrr_keys_deck(d, key, sizeof key) && (kn = xrr_keys_index(key)) >= 0) s->key = (uint8_t)(1 + kn / 2 + (kn & 1) * 12);
    if (!rrp_deck_tempo(d, &t)) s->bpm_x100 = t.own;
    if (!rrp_deck_transport(d, &tr, &seen) && tr.total_ms > 0) s->len_ms = (unsigned)tr.total_ms;
    int n = grid(d) ? xrr_wave_sections_copy(d, ph, TC_PHRASES) : 0;
    for (int i = 0; i < n; i++) {
        if (ph[i].beat >= g_d[d].g.n || beat_read(&g_d[d].beats, ph[i].beat, &b)) continue;
        int64_t at = (int64_t)b.ms + g_d[d].g.offset_ms;
        s->phrase[s->phrases++] = (unsigned)(at < 0 ? 0 : at > 0xffffff ? 0xffffff : at) | (unsigned)ph[i].kind << 24;
    }
}

/* ---- the mixer ---- */
static int unit(uint32_t w, uint16_t *out)             /* a float from 0 to 1, in 1/1000 */
{
    float f; memcpy(&f, &w, 4);
    if (!(f >= 0.0f && f <= 1.0f)) return -1;
    *out = (uint16_t)(f * 1000.0f + 0.5f);
    return 0;
}
int tele_mix(struct tele_mix *o)
{
    uint32_t me, v[2], mo, w, c[IC_READ / 4], k[3];
    int have = 0;
    memset(o, 0, sizeof *o);
    if (rrp_peek_word(A_ME_SINGLETON, &me) || !me || rrp_peek(me, v, 8) || !v[0] || v[1] < v[0] || v[1] - v[0] > 64) return -1;
    if (rrp_peek_word(me + ME_MASTER, &mo) || !mo || rrp_peek_word(mo + MO_XFADER, &w) || unit(w, &o->cross)) return -1;
    for (uint32_t p = v[0], ch; p + 4 <= v[1] && have != 3; p += 4) {
        if (rrp_peek_word(p, &ch) || !ch || rrp_peek_word(ch, &w) || w != MIXCH_VPTR || rrp_peek(ch, c, sizeof c)) continue;
        uint32_t d = c[IC_NUMBER / 4];
        if (d > 1) continue;
        uint16_t *kn = o->knob[d];
        if (unit(c[IC_FADER / 4], kn + KN_FADER) || unit(c[IC_TRIM / 4], kn + KN_TRIM)) return -1;
        if (!c[IC_EQ_ACTIVE / 4] || rrp_peek(c[IC_EQ_ACTIVE / 4] + EQO_KNOBS, k, sizeof k) || unit(k[0], kn + KN_HI) || unit(k[1], kn + KN_MID) || unit(k[2], kn + KN_LOW)) return -1;
        if (!c[IC_CFX / 4] || rrp_peek_word(c[IC_CFX / 4] + CFX_COLOR, &w) || unit(w, kn + KN_COLOR)) return -1;
        o->cfx[d] = c[IC_CFX_TYPE / 4] & 0xff;
        o->curves |= (c[IC_FADER_CURVE / 4] & 15) | (c[IC_XF_CURVE / 4] & 15) << 4 | (c[IC_XF_SIDE / 4] & 3) << (8 + 4 * d);
        have |= 1 << d;
    }
    int bank = 0, banks = 0, on = 0;
    if (!xrr_cfx_info(&bank, &banks, &on) && on) for (int d = 0; d < 2; d++) o->cfx[d] |= (unsigned)(bank + 1) << 8;
    return have == 3 ? 0 : -1;
}
unsigned tele_bfx(void)
{
    int type = 0, on = 0;
    if (xrr_rrfx_info(&type, &on)) type = 0;
    return (unsigned)(type & 0xff) | (xrr_beatfx_on() == 1 ? 0x100u : 0);
}
