/* dd_show.c -- ExtendRR, the deck demo: the picture, by the painters that decks 3 and 4 are to have one day. See dd_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Decks 1 and 2 are the player's own and shown as CDJ View shows them. The cross fader is drawn as deck 3's volume. In the
 * last line always: that nobody hears decks 3 and 4, which layout this is, and what the two processors have left.
 */
#include "../../core/xrr.h"
#include "../keys/keys.h"
#include "dd_int.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const DD_NAME[DD_LAYOUTS] = { "STACKED, 4 DECKS", "STACKED, 3 DECKS", "VERTICAL, 4 DECKS", "VERTICAL, 3 DECKS" };          /* the words of the menu's row "Layout" */
static struct show { struct cdjv_canvas c; struct dk_scene q; struct cdjv_state s; } *g_v;

uint16_t *dd_show_open(void) { if (!g_v) g_v = calloc(1, sizeof *g_v); return g_v ? g_v->c.px : NULL; }
void dd_show_close(void) { free(g_v); g_v = NULL; }
static void keys(struct dk_scene *q, const struct cdjv_state *s)         /* one way to write them, and which go with the deck that is heard */
{
    int n[4], lead = q->hands.level[1] > q->hands.level[0];
    for (int i = 0; i < 4; i++) {
        struct cdjv_deck *k = &q->song[i]; char t[sizeof k->key];
        const char *in = i < 2 ? s->deck[i].key : k->key; int has = i < 2 ? s->deck[i].have & CDJV_KEY : k->have & CDJV_KEY;
        n[i] = has ? xrr_keys_index(in) : -1;
        if (i > 1 && has) { xrr_keys_text(k->key, t, sizeof t); memcpy(k->key, t, sizeof t); }
    }
    for (int i = 0; i < 4; i++) {                                        /* the same, its neighbours, or the other letter */
        int a = n[i], b = n[i == lead ? !lead : lead], d = a < 0 || b < 0 ? 99 : ((a >> 1) - (b >> 1) + 12) % 12;
        q->fits[i] = a >= 0 && b >= 0 && ((a == b) || (d == 0) || ((a & 1) == (b & 1) && (d == 1 || d == 11)));
    }
}
void dd_show_draw(const struct cdjv_state *s, int layout, int zoom, int cross, int hint)
{
    static const uint8_t SIDE[2] = { 0, 1 };                             /* deck 3 on deck 1's side, deck 4 on deck 2's */
    struct show *v = g_v; int fader[2], pct[2]; char a[8], b[8];
    if (!v) return;
    struct dk_scene *q = &v->q;
    pthread_mutex_lock(&dd_about_m);                                     /* the waveforms stay where they are while they are drawn */
    memset(q, 0, sizeof *q); v->s = *s;
    v->s.zoom_q8 = (uint16_t)(320 << (zoom < 0 ? 0 : zoom > 2 ? 2 : zoom)); v->s.bar_px = 0; v->s.whole = 0; v->s.extra = CDJV_X_BARS | CDJV_X_SECTIONS; v->s.playhead_q8 = 84;
    for (int d = 0; d < 2; d++) {
        q->song[d] = s->deck[d]; q->view[d] = q->on[d] = DR_OWN; q->box[d].song = DR_OWN; q->box[d].bar = -1;
        fader[d] = s->deck[d].have & CDJV_MIX ? s->deck[d].level * 1000 / 256 : s->deck[d].playing ? 1000 : 0;
        if (fader[d] > 1000) fader[d] = 1000;
    }
    q->next = DR_NONE; q->silent = 1;
    q->cross = (int16_t)(cross < 0 ? 0 : 1 + (cross > 1000 ? 1000 : cross));
    dk_hands(q, SIDE, fader); dd_play_scene(q); keys(q, s);
    dd_play_free(pct);
    snprintf(a, sizeof a, pct[0] < 0 ? "-" : "%d", pct[0]); snprintf(b, sizeof b, pct[1] < 0 ? "-" : "%d", pct[1]);
    q->foot = "DEMO: DECKS 3, 4 ARE SILENT. BACK ENDS IT";                /* it has no end of its own, so no time that is left */
    snprintf(q->foot2, sizeof q->foot2, hint ? "TURN: layout   PUSH: zoom   BACK: end the demo" : "%s   CPU FREE %s, %s %%", DD_NAME[layout], a, b);
    if (layout == DD_UPRIGHT4 || layout == DD_UPRIGHT3) dk_columns_draw(&v->s, q, &v->c); else dk_rows_draw(&v->s, q, &v->c);
    pthread_mutex_unlock(&dd_about_m);
}
