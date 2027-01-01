/* deckline.c -- ExtendRR: what every deck does, in one line, for the menu over the whole screen (see full.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The song, the time left, the BPM as it is heard, ON AIR once the channel fader is up, and in place of the song whatever the
 * player has to say about that deck (E-8302, EMERGENCY LOOP). Read as CDJ View reads it (cdjfeed.c), which has a thread of its own.
 * Decks 1 and 2 are the player's; what comes after them is asked in ask/dc_line.h.
 */
#include "../../core/xrr.h"
#include "../../platform/bpm.h"
#include "../../platform/decks.h"
#include "../../platform/songfile.h"
#include "../../platform/stockui.h"
#include "../browse/browse.h"
#include "../keep/decksong.h"
#include "../../ask/dc_line.h"
#include "../../ask/full.h"
#include "../../ask/rows.h"

XRR_MAY_LACK(cdjv_feed_says);      /* cdjfeed.c */

#define ON_AIR     6                             /* of 256, as in CDJ View */
#define SOON_S     30
#define AGAIN_MS   1000                          /* a title that is not known yet */

static void name_of(int d, int kind, uint32_t id, char *o, size_t n, long now)
{
    static struct { int kind, found; uint32_t id; long at; char t[160]; } was[2];
    char artist[160], path[512];
    if (was[d].kind != kind || was[d].id != id) { was[d].kind = kind; was[d].id = id; was[d].found = 0; was[d].at = 0; was[d].t[0] = 0; }
    if (!was[d].found && (!was[d].at || now - was[d].at >= AGAIN_MS)) {
        was[d].at = now;
        was[d].found = !xrr_browse_track(kind, id, was[d].t, artist, sizeof was[d].t);
        if (!was[d].found && !was[d].t[0] && !rrp_deck_path(d, path, sizeof path)) {      /* not in the stick's library: its file */
            char *a = strrchr(path, '/'), *z; a = a ? a + 1 : path; z = strrchr(a, '.');
            if (z && z > a) *z = 0;
            snprintf(was[d].t, sizeof was[d].t, "%.*s", (int)sizeof was[d].t - 1, a);
        }
    }
    struct xrr_kept k;                           /* nobody asked while its stick was in: Song rescue wrote it down then */
    if (!was[d].t[0] && xrr_kept && xrr_kept(d, &k) && k.kind == kind && k.id == id) snprintf(was[d].t, sizeof was[d].t, "%s", k.title);
    snprintf(o, n, "%.*s", (int)n - 1, was[d].t);
}

static void time_left(fm_deck *k, int elapsed, int total, int plays)
{
    int s = total > elapsed ? (total - elapsed) / 1000 : 0;
    k->playing = plays != 0; k->soon = k->playing && s < SOON_S;
    snprintf(k->left, sizeof k->left, "-%d:%02d", s / 60 % 1000, s % 60);
}
static void bpm_text(fm_deck *k, unsigned bpm) { if (bpm >= 100 && bpm < 100000) snprintf(k->bpm, sizeof k->bpm, BPM1_F, BPM1(bpm)); }

void deckline_read(fm_deck out[2], long now)
{
    for (int d = 0; d < 2; d++) {
        fm_deck *k = &out[d], was = *k; struct rrp_transport tr; struct rrp_mix mix;
        uint32_t state = 0, id = 0, seen; int kind = 0, unit, bad = 0, gone, msg = rrp_stock_deck_message(d); unsigned bpm = 0;
        const char *says = msg > 0 && cdjv_feed_says ? cdjv_feed_says(msg, &bad) : NULL;
        memset(k, 0, sizeof *k);
        if (says) { snprintf(k->msg, sizeof k->msg, "%s", says); k->bad = (uint8_t)bad; }
        const int way = rrp_loads_now(d, &kind, &id);
        if (way == RRP_LOADS) { k->loaded = 1; name_of(d, kind, id, k->title, sizeof k->title, now); snprintf(k->left, sizeof k->left, "%s", rrp_loads_say(way)); continue; }          /* where its time will be */
        if (way && !k->msg[0]) { snprintf(k->msg, sizeof k->msg, "%s", rrp_loads_say(way)); k->bad = 1; }
        if (deck_song_now(d, &state, &kind, &id, &gone) || state != RRP_DECK_LOADED) continue;
        k->loaded = 1;
        char path[512];
        if (!rrp_deck_path(d, path, sizeof path)) k->flac = (uint8_t)(rrp_file_type(path) == RRP_FILE_FLAC && xrr_cfg_on("cdjview_file", 0));
        name_of(d, kind, id, k->title, sizeof k->title, now);
        int rc = rrp_deck_transport(d, &tr, &seen);
        if (gone) { int at, total;
            k->playing = !xrr_keep_plays || xrr_keep_plays(d);
            if (xrr_keep_clock && xrr_keep_clock(d, &at, &total)) time_left(k, at, total, k->playing);
        } else if (!rc && tr.total_ms > 0) {
            time_left(k, tr.elapsed_ms, tr.total_ms, tr.playing != 0);
        } else if (rc == RRP_TR_MOVING) { k->playing = was.playing; k->soon = was.soon; memcpy(k->left, was.left, sizeof k->left); }      /* caught in the middle of an update */
        rrp_deck_bpm(d, &bpm, &unit);
        bpm_text(k, bpm);
        k->air = !rrp_deck_mix(d, &mix) && mix.level >= ON_AIR;
    }
}
int deckline_all(fm_deck out[FM_DECKS], long now)
{
    const int n = decks_now(); struct xdeck x;
    deckline_read(out, now);
    for (int d = 2; d < FM_DECKS; d++) {
        fm_deck *k = &out[d];
        memset(k, 0, sizeof *k);                 /* compared as bytes */
        if (d >= n || !xdeck_now(d, &x) || !(x.loaded || x.loads)) continue;
        k->loaded = 1; snprintf(k->title, sizeof k->title, "%.*s", (int)sizeof k->title - 1, x.title);
        k->flac = (uint8_t)(x.file_type == RRP_FILE_FLAC && xrr_cfg_on("cdjview_file", 0));
        if (x.loads) snprintf(k->left, sizeof k->left, "LOADING");           /* the time comes there */
        else if (x.total_ms > 0) time_left(k, x.elapsed_ms, x.total_ms, x.playing);
        if (!x.loads) bpm_text(k, x.bpm_x100);
        k->air = x.level >= ON_AIR;
    }
    return n;
}
