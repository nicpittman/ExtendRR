/* dc_line.c -- ExtendRR, deck C: what it does, for the screens that show every deck (dc_line.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * From what the thread that keeps it in time has put into D every 10 ms. The engine is not asked.
 */
#include "deckc_int.h"
#include "../../ask/dc_line.h"

XRR_MAY_LACK(xrr_deck4_on);         /* the fourth deck, once somebody has it */
int xrr_decks(void) { return xrr_deckc_shows(); }
int xrr_xdeck(int d, struct xdeck *o)
{
    memset(o, 0, sizeof *o);
    if (d < 2 || d >= xrr_deckc_shows()) return 0;
    dc_lock(0); const int wakes = dk_wakes(d - 2);
    if (wakes) { const struct dc_song *const s = &DS.wish.song; o->loads = 1; o->kind = s->kind; o->id = s->id; o->bpm_x100 = s->bpm_x100; snprintf(o->title, sizeof o->title, "%.*s", (int)sizeof o->title - 1, s->title); snprintf(o->key, sizeof o->key, "%.*s", (int)sizeof o->key - 1, s->key); }
    dc_unlock();
    if (wakes) return 1;
    if (d - 2 >= DS.ours || dc_mode_now() == DC_OFF) return 0;
    dc_lock(d - 2);
    const struct xd_info *x = &D.x; const int is = x->state >= XD_LOADING && x->state <= XD_ENDED;
    if (is) {
        const int32_t pos = x->pos > 0 ? x->pos : 0;
        o->loads = x->state == XD_LOADING; o->loaded = !o->loads; o->playing = x->state == XD_PLAYING; o->reads = (uint8_t)xd_loads(x); o->phones = D.in.cue == 1;
        o->kind = x->kind; o->id = x->id; o->file_type = x->file_type; o->bpm_x100 = (uint32_t)((int64_t)x->bpm_x100 * (100000 + x->tempo) / 100000);
        o->elapsed_ms = (int)((int64_t)pos * 10 / 441); o->total_ms = (int)((int64_t)x->len * 10 / 441);
        memcpy(o->title, x->title, sizeof o->title); if (o->loads) { o->kind = D.song.kind; o->id = D.song.id; snprintf(o->title, sizeof o->title, "%.*s", (int)sizeof o->title - 1, D.song.title); }          /* the engine may not have said it yet */
        memcpy(o->key, D.song.key, sizeof o->key);
    }
    /* a channel of its own, or the place of a deck that is done */
    o->level = D.in.own ? D.in.pct * 256 / 100 : D.in.seat >= 0 ? D.in.d[D.in.seat & 1].level : 0;
    dc_unlock();
    o->title[sizeof o->title - 1] = 0; o->key[sizeof o->key - 1] = 0;
    return 1;
}
