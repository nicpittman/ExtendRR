/* gro_room.c -- ExtendRR: the groovebox: which deck it follows, where that song's beats are, and its key. See gro_mod.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Reads only. It follows the sync MASTER while that plays, else the deck that plays; or, with BEAT at DECK 1 or DECK 2, that one only, and waits
 * while it stands. The beats are the ones the player uses itself:
 * the two around the place where the song is become a straight line for the sound thread, which asks for the place in every block.
 * As in deck 3 (dc_room.c): with Master Tempo on the sound comes TSM_MT_LATE later for each per cent of tempo.
 */
#include "../../platform/decks.h"
#include "../../platform/peek.h"
#include "../keys/keys.h"
#include "../phrases/phrases.h"
#include "../../ask/beatgrid.h"
#include "../wave/wave.h"
#include "gro_mod.h"

#define SECS 128                           /* more than that no song has; a long mix goes on as set */
typedef long  (*fn_pe_ch)(void *pe, int ch);
typedef void *(*fn_pl_ptr)(void *pl);

int gro_room_known(void)
{
    static const uint32_t C[][2] = { { A_PE_GETPOS, PE_GET_W0 }, { A_PE_GETPOS + 4, PE_GET_W1 }, { A_PE_ISPLAY, PE_GET_W0 }, { A_PE_ISPLAY + 4, PE_GET_W1 }, { A_PL_BEATPOS, PL_BEATPOS_W0 }, { A_PL_BEATPOS + 4, PL_BEATPOS_W1 } };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) {
        uint32_t w = 0;
        if (rrp_peek_word(C[i][0], &w) || w != C[i][1]) { xrr_log("GROOVE_REFUSED 0x%x holds %08x, expected %08x", (unsigned)C[i][0], (unsigned)w, (unsigned)C[i][1]); return 0; }
    }
    return 1;
}
struct ref { uint32_t beats; struct bm_grid g; };
static int beat(void *c, uint32_t i, struct bm_beat *o) { return rrp_peek(((struct ref *)c)->beats + 8 * i, o, 8); }
static int grid_of(uint32_t e, int d, uint32_t w[6])
{
    uint32_t b = 0, pl = 0, vt = 0;
    if (rrp_peek_word(e + PE_PLAYERS, &b) || !b || rrp_peek_word(b + 4 * (uint32_t)d, &pl) || !pl || rrp_peek_word(pl, &vt) || vt != PLE_VTBL) return -1;
    uint32_t bp = (uint32_t)(uintptr_t)CALL(fn_pl_ptr, A_PL_BEATPOS)((void *)(uintptr_t)pl);
    return bp && !rrp_peek(bp, w, 24) && w[0] && w[BP_BEATS / 4] && w[BP_BEATS / 4 + 1] > w[BP_BEATS / 4] && (w[BP_BEATS / 4 + 1] - w[BP_BEATS / 4]) % 8 == 0 ? 0 : -1;
}
/* the beats around the place as a line */
static int line_of(uint32_t e, int d, struct gro_line *l)
{
    static struct ref r[2]; uint32_t w[6], n, bar; int64_t q;
    if (grid_of(e, d, w)) { r[d].beats = 0; return -1; }
    n = (w[BP_BEATS / 4 + 1] - w[BP_BEATS / 4]) / 8;
    if (r[d].beats != w[BP_BEATS / 4] || r[d].g.n != n || r[d].g.offset_ms != (int32_t)w[BP_OFFSET / 4]) {
        r[d].beats = w[BP_BEATS / 4];
        r[d].g = (struct bm_grid){ .read = beat, .ctx = &r[d], .n = n, .offset_ms = (int32_t)w[BP_OFFSET / 4] };
    }
    struct bm_grid *g = &r[d].g;
    if (bm_grid_at(g, (int32_t)CALL(fn_pe_ch, A_PE_GETPOS)((void *)(uintptr_t)e, d), &q, &bar) || g->a.bar - 1u > 3) return -1;
    l->pos = (int32_t)(((int64_t)g->a.ms + g->offset_ms) * 441 / 10);
    l->q = (int64_t)g->i * GRO_BEAT;
    l->qpf = (int32_t)(GRO_BEAT * 10 / ((int64_t)(g->b.ms - g->a.ms) * 441));
    l->one = (int)((g->i + 4 - (g->a.bar - 1)) % 4);
    return 0;
}
static int key_of(int d)
{
    char t[16] = "";
    return xrr_keys_deck(d, t, sizeof t) ? -1 : xrr_keys_index(t);
}
/* The sections of the song on this deck, with the names that the views show. They come with its waveform, some time after the song. Four times a second:
 * asking for them also keeps the wave module reading, whatever screen is up */
static struct gro_sec g_sec[SECS]; static int g_secs;
static void sections(struct gro_room *r, int d, int one)
{
    static struct xrr_phrase ph[SECS]; struct xrr_wave_bands w;
    int there = !xrr_wave_hold(d, &w);
    if (there) xrr_wave_release();
    g_secs = gro_song_secs(ph, xrr_wave_sections_copy(d, ph, SECS), one, g_sec, SECS);
    r->reads = !g_secs && !there && xrr_wave_reading(d) > 0;
    static int told = -2; int is = r->reads ? -1 : g_secs * 2 + d;         /* once for each song */
    if (is == told || is < 0) { if (is < 0) told = is; return; }
    told = is;
    if (g_secs) xrr_log("GROOVE goes along with deck %d: %d parts", d + 1, g_secs); else xrr_log("GROOVE deck %d: no phrases in this song, it plays as set", d + 1);
}
/* what the song asks for now and in its next bar, for the sound thread */
static void plan_of(struct gro_room *r, const struct gro_line *l, struct gro_plan *p)
{
    int follow = GRO_GET(gro_dj.follow); unsigned which = GRO_GET(gro_dj.which);
    p->bar = gro_song_bar_of(l->q, l->one);
    for (int i = 0; i < 2; i++) gro_song_bar(g_sec, g_secs, p->bar + i, follow, which, &p->b[i]);
    gro_song_look(g_sec, g_secs, p->bar, &r->at);
}
void gro_room_look(struct gro_room *r, unsigned n)
{
    static struct rrp_tempo t[2]; static int known[2], master = -1, own_key[2] = { -1, -1 };
    struct gro_place p; uint32_t e = 0; int plays[2] = { 0, 0 }, d;
    memset(&p, 0, sizeof p);
    if (rrp_peek_word(PE_CELL, &e)) e = 0;
    if (e) for (d = 0; d < 2; d++) plays[d] = (CALL(fn_pe_ch, A_PE_ISPLAY)((void *)(uintptr_t)e, d) & 0xff) != 0;
    if (n % 5 == 0) {                             /* what changes slowly */
        static struct rrp_status st; int m = -1;
        for (d = 0; d < 2; d++) {
            known[d] = !rrp_deck_tempo(d, &t[d]) && t[d].own && t[d].bpm;
            if (!rrp_deck_status(d, &st) && st.master) m = d;
            if (n % 50 == 0) own_key[d] = key_of(d);
        }
        master = m;
    }
    const int beat = GRO_GET(gro_dj.beat);
    d = beat ? plays[beat - 1] ? beat - 1 : -1 : plays[0] && plays[1] ? (master >= 0 ? master : r->deck >= 0 ? r->deck : 0) : plays[0] ? 0 : plays[1] ? 1 : -1;
    int other = d != r->deck;
    if (other && d >= 0) own_key[d] = key_of(d);
    if (other) g_secs = 0;
    r->deck = d; r->grid = 0; r->free = d >= 0 && !plays[1 - d] ? 1 - d : -1;
    /* its deck plays a song now: the channel is the song's (gro_chan.c gave way at once), and the groove is in the headphones again */
    static int began; int on = GRO_GET(gro_dj.room) - GRO_FADER; began = on >= 0 && plays[on] ? began + 1 : 0;
    if (began > 30) { char s[64]; GRO_SET(gro_dj.room, 0); GRO_SET(gro_dj.pick, 0); __atomic_add_fetch(&gro_dj.turn, 1, __ATOMIC_SEQ_CST); snprintf(s, sizeof s, "DECK %d PLAYS A SONG: GROOVEBOX IN THE HEADPHONES", on + 1); gro_say(s, 6000); began = 0; }
    if (d >= 0) {
        int32_t tempo = known[d] ? (int32_t)(((int64_t)t[d].bpm - t[d].own) * 65536 / t[d].own) : 0;
        p.line.speed = 65536 + tempo; p.engine = e; p.deck = d;
        p.line.ok = r->grid = !line_of(e, d, &p.line);
        r->mt = known[d] && t[d].master_tempo; r->bpm_x100 = known[d] ? (int)t[d].bpm : 0;
        p.line.late = r->mt ? (int32_t)((int64_t)TSM_MT_LATE * tempo / 65536) : 0;
        r->pitch = r->mt ? 65536 : 65536 + tempo;
        r->key_auto = own_key[d];
        if (r->grid && (other || n % 25 == 0)) sections(r, d, p.line.one);
        if (r->grid) plan_of(r, &p.line, &p.line.plan);
    }
    r->secs = d >= 0 && r->grid ? g_secs : 0;
    gro_out_place(&p); gro_out_pitch(r->pitch ? r->pitch : 65536);
}
