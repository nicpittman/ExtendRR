/* gro_song.c -- ExtendRR: the groovebox goes along with the song: what a bar of it asks for. See gro_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * What is really known of a song: its beat grid, its key, and its sections. The sections are the ones that the views show
 * (phrases.h): INTRO, FULL, BREAK, BUILD, OUTRO from the sound of its bass, or rekordbox's own names, as the setting `sections` says.
 * rekordbox has to have analysed its phrases. The chords that the song itself plays are not known, so ours only stay in its key.
 *
 *   FULL    as the DJ set it. The chord changes every two bars, one stab a bar
 *   BREAK   few hits: hats and percussion at ENERGY 1, no clap, no kick. The chord comes again and again
 *   BUILD   as a break, and more with every quarter of it; the clap from its half on
 *   INTRO, OUTRO   ENERGY 2 at most, so there is room for the other song. No chord by itself
 *   the last bar before another section   a fill, a longer one before FULL, and there without the kick on its last beat
 *
 * The DJ's own setting is never exceeded: this only takes hits away, but for the fills and the chords. Plain C, the own thread.
 */
#include <string.h>
#include "gro_int.h"
#include "../phrases/phrases.h"

int gro_song_kind(int phr)
{
    switch (phr) {
    case PHR_INTRO: return GRO_S_INTRO;
    case PHR_OUTRO: return GRO_S_OUTRO;
    case PHR_BUILD: return GRO_S_BUILD;
    case PHR_BREAK: case PHR_DOWN: case PHR_BRIDGE: return GRO_S_BREAK;
    case PHR_FULL: case PHR_CHORUS: case PHR_UP: case PHR_VERSE: return GRO_S_FULL;
    default: return GRO_S_NONE;
    }
}
static int32_t floor4(int32_t x) { return x >= 0 ? x / 4 : -((3 - x) / 4); }
int32_t gro_song_bar_of(int64_t q, int one) { return floor4((int32_t)(q / GRO_BEAT) - one); }
/* Two sections after each other with one name are one. An edge beside a bar's first beat goes to the nearest one */
int gro_song_secs(const struct xrr_phrase *p, int n, int one, struct gro_sec *out, int room)
{
    int k = 0;
    for (int i = 0; i < n; i++) {
        struct gro_sec s = { floor4((int32_t)p[i].beat - one + 2), p[i].kind };
        if (k && out[k - 1].kind == s.kind) continue;
        if (k && out[k - 1].bar >= s.bar) k--;                        /* one of no length */
        if (k == room) break;
        out[k++] = s;
    }
    return k;
}
void gro_song_look(const struct gro_sec *s, int n, int32_t bar, struct gro_where *w)
{
    int i = 0;
    memset(w, 0, sizeof *w); w->left = -1;
    while (i < n && s[i].bar <= bar) i++;
    if (i < n) { w->next = s[i].kind; w->left = s[i].bar - bar; }
    if (i) { w->kind = s[i - 1].kind; w->nth = bar - s[i - 1].bar; }
}
void gro_song_bar(const struct gro_sec *s, int n, int32_t bar, int follow, unsigned which, struct gro_bar *o)
{
    struct gro_where w; int len, is, to;
    *o = (struct gro_bar){ .most = 4, .parts = (1 << GRO_PARTS) - 1 };
    if (!n || follow <= GRO_FOLLOW_OFF || follow >= GRO_FOLLOWS) return;
    gro_song_look(s, n, bar, &w);
    if (!w.kind && w.left < 0) return;
    is = gro_song_kind(w.kind); to = gro_song_kind(w.next);
    o->on = 1; o->nth = (uint8_t)(w.nth & 7); len = w.left < 0 ? 0 : w.nth + w.left;
    if (w.left == 1) o->fill = to == GRO_S_FULL && is != GRO_S_FULL ? 2 : 1;
    switch (is) {
    case GRO_S_INTRO: case GRO_S_OUTRO: o->most = 2; break;
    case GRO_S_BREAK: o->most = 1; o->parts = 1 << GRO_P_HATS | 1 << GRO_P_PERC; break;
    case GRO_S_BUILD: {
        int quarter = len > 0 ? w.nth * 4 / len : 0;
        o->most = (uint8_t)(1 + quarter); o->parts = (uint8_t)(1 << GRO_P_HATS | 1 << GRO_P_PERC | (quarter >= 2 ? 1 << GRO_P_CLAP : 0)); break; }
    default: break;
    }
    if (follow == GRO_FOLLOW_ALL && (is == GRO_S_FULL || is == GRO_S_BREAK || is == GRO_S_BUILD)) {
        o->chord = (uint8_t)(1 + gro_cset_order(which, w.nth / 2)); o->again = is != GRO_S_FULL;
    }
}
