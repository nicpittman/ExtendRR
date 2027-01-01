/* deck_columns.c -- ExtendRR: CDJ View with three or four decks: upright waveforms side by side (deck_scene.h). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Decks 3, 1 | 2, 4 from left to right: each hand's decks on its side. Deck 3 or 4 moves over if the other hand takes it. What comes is above the line for
 * "now", which goes through all of them; on the outer side of each waveform the whole song, in the same direction,
 * so the waveforms of decks 1 and 2 meet in the middle. Filled numbers, the red bar and dark waveforms mean what they mean in the rows (deck_row.c).
 */
#include <stdio.h>
#include <string.h>
#include "deck_look.h"

enum { MAGIC = 0x434f4c53, TOP = 46, LEN = 300, NOW = 256, END = TOP + LEN, HEAD = END - 1 - NOW, WORDS_Y = END + 6, LOW = 454 };
struct column { struct dk_head head; struct lane_view lane; struct ring_key ring; struct over_cols cols; struct over_view over; };
struct priv { uint32_t magic, set; struct column col[4]; struct cdjv_state fx; char keys[40]; };
_Static_assert(sizeof(struct priv) <= sizeof ((struct cdjv_canvas *)0)->priv, "priv fits");
_Static_assert(LEN * 3 * 92 <= sizeof ((struct cdjv_canvas *)0)->ring / 2 && LEN * 4 * 69 <= sizeof ((struct cdjv_canvas *)0)->ring / 2, "the rings fit");

static int right(struct cv *v, int x, int y, const char *t, int font, uint16_t c) { x -= cv_text_w(t, font); cv_text(v, x, y, t, font, c); return x; }
/* the player's own message: the whole box, on two lines if it is long */
static void message(struct cv *v, int x, int y, int w, int h, const struct dk_head *d)
{
    char a[sizeof d->word]; const char *b = ""; uint16_t c = dk_word_ink(d); int f = cv_text_w(d->word, T_S) <= w - 8 ? T_S : T_CHIP;
    memcpy(a, d->word, sizeof a);
    for (int n = (int)strlen(a); n-- > 0 && cv_text_w(a, f) > w - 8;) if (a[n] == ' ') { a[n] = 0; b = d->word + n + 1; }          /* as many words as fit */
    cv_rect(v, x, y, w, h, T_BG); cv_frame(v, x, y, w, h, c);
    cv_text_mid(v, x, y, w, *b ? h / 2 + 2 : h, a, f, c); cv_text_mid(v, x, y + h / 2 - 1, w, h / 2, b, f, c);
}
static void words_draw(struct cv *v, const struct cdjv_state *s, const struct cdjv_deck *k, const struct dk_head *h, int x, int w)
{
    uint16_t c = dk_deck_color(h->n - 1);
    int r = x + w, y = WORDS_Y, at, room = cdjv_file_title_w(s, k, w - 46 - (h->phones ? 26 : 0));
    cv_rect(v, x, 0, w, TOP, T_BG); cv_rect(v, x, END, w, LOW - END, T_BG);
    if (h->red) cv_rect(v, x + 43, 0, w - 43, TOP - 2, T_END);
    dk_number(v, x, 2, 34, 38, h); dk_air(v, x + 36, 2, 38, h);
    cdjv_file_chip(v, r, 2, 18, h->flac);
    cv_text(v, x + 46, 5, h->title, T_S, h->how == WAVE_HEARD || h->solid ? T_TEXT : T_DIM);
    if (h->word[0] && !h->msg) {
        char t[sizeof h->word], *end; memcpy(t, h->word, sizeof t);
        if (cv_text_w(t, T_S) > room && (end = strchr(t, ':')) != NULL) *end = 0;          /* VINYL: it stands in that deck's column */
        cv_text(v, x + 46, 26, t, cv_text_w(t, T_S) <= room ? T_S : T_CHIP, dk_word_ink(h));
    }
    else cv_text(v, x + 46, 26, h->artist, T_S, h->red ? T_TEXT : T_DIM);
    if (h->phones) dk_phones(v, r - 18, 24, c);

    at = dk_time(v, x, y + 2, T_KEY, h);
    dk_play(v, r - 14, y + 8, h->play);
    const char *chip[2] = { h->loop, h->slip ? "SLIP" : "" };    /* left of the play sign, never over the time: "1/8" for LOOP 1/8, or nothing. The waveform shows both */
    for (int i = 0, e = r - 20; i < 2; i++) {
        const char *s = chip[i]; if (!i && s[0] && s[4] == ' ' && e - cv_chip(v, 0, 0, 0, s, 0, 1) < at + 4) s += 5;
        int l = e - cv_chip(v, 0, 0, 0, s, 0, 1);
        if (s[0] && l >= at + 4) { cv_chip(v, l, y + 6, 18, s, i ? T_SLIP : T_LOOP, 1); e = l - 4; }
    }
    y += 36;
    if (h->say[0] && h->sub[0]) cv_text_mid(v, x, y, w, 16, h->sub, cv_text_w(h->sub, T_S) <= w ? T_S : T_CHIP, T_TEXT);
    else {
        int left = cv_text(v, x, y + 1, h->pitch, T_S, T_DIM), k = right(v, r, y - 1, h->key, T_M, h->fits ? T_OK : T_TEXT);
        if (h->cross) { char t[20]; snprintf(t, sizeof t, "X-FADER %d", h->cross - 1); if (cv_text_w(t, T_CHIP) <= k - left - 8) cv_text_mid(v, left, y + 1, k - left, 14, t, T_CHIP, c); }
        if (h->fader >= 0 && h->n > 2) { char t[] = "FADER 1"; t[6] = (char)('1' + h->fader); int f = cv_text_w(t, T_S) <= k - left - 12 ? T_S : T_CHIP; if (cv_text_w(t, f) <= k - left - 8) cv_text_mid(v, left, y + 1, k - left, 14, t, f, c); }
    }
    if (h->msg) message(v, x, y + 24, w, 32, h); else if (h->say[0]) dk_say(v, x, y + 24, w, 32, h); else dk_bpm(v, x, y + 24, w, 32, T_M, h);
}

static void column_draw(struct cdjv_canvas *c, struct column *p, uint16_t *ring, const struct cdjv_state *s, const struct dk_scene *q, int i, int x, int w, int ext, int full)          /* the whole song on the outer side: the waveforms of decks 1 and 2 meet in the middle */
{
    static struct cdjv_state one;                                        /* the painters take the song from a state */
    const struct cdjv_deck *k = dk_deck(s, q, i); int side = q->hands.side[i] ? 1 : -1, ow = w - 2 * ext - 4, wx = side > 0 ? x - 1 : x + w + 2 - 2 * ext, ox = side > 0 ? x + w - ow : x, redo = 0;
    struct cv v = { c->px, x, 0, x + w, LOW, 0 }; struct dk_head h; struct lane_view lv; struct over_view o; struct lane_geom g = { .x = wx, .y = TOP, .w = LEN, .h = 2 * ext, .ext = ext, .head = HEAD, .up = 1, .side = side };
    const struct cdjv_rect song = { (int16_t)ox, TOP, (int16_t)ow, LEN }, cols = upright_cols(&song);

    dk_head_of(s, q, i, &h); dk_names(s, k, &h, T_S, w - 46, w - 46);
    if (full || !dk_only_time(&p->head, &h)) { words_draw(&v, s, k, &h, x, w); if (!full) { dk_changed(c, x, 0, w, TOP); dk_changed(c, x, END, w, LOW - END); } }
    else if (memcmp(&h, &p->head, sizeof h)) { int l = dk_time(NULL, 0, 0, T_KEY, &h); cv_rect(&v, x, WORDS_Y, l, 32, T_BG); dk_time(&v, x, WORDS_Y + 2, T_KEY, &h); dk_changed(c, x, WORDS_Y, l, 32); }

    one = *s; one.deck[i & 1] = *k; g.how = h.how;
    wave_peaks(k, &c->peaks[i]); lane_resolve(&one, i & 1, &g, &lv);
    if (lv.msg != 1 && lv.msg != 2) redo = lane_ring(&one, i & 1, &g, lv.first, &c->peaks[i], &p->ring, ring, &c->px_new);
    v.y0 = TOP; v.y1 = END;
    if (full || redo || memcmp(&lv, &p->lane, sizeof lv)) {
        v.x0 = wx; v.x1 = wx + 2 * ext;
        upright_lane(&v, &g, &lv, ring);
        if (!full) dk_changed(c, wx, TOP, 2 * ext, LEN);
    }
    over_resolve(&one, i & 1, &cols, &c->peaks[i], &p->cols, &o);
    if (full || h.how != p->head.how || memcmp(&o, &p->over, sizeof o)) {
        v.x0 = ox; v.x1 = ox + ow;
        upright_over(&v, &song, &o, &p->cols, side, h.how);
        if (!full) dk_changed(c, ox, TOP, ow, LEN);
    }
    p->head = h; p->lane = lv; p->over = o; c->px_drawn += v.n;
}

int dk_columns_draw(const struct cdjv_state *s, const struct dk_scene *q, struct cdjv_canvas *c)
{
    struct priv *p = (struct priv *)(void *)c->priv; struct cv all = { c->px, 0, 0, CDJV_W, CDJV_H, 0 };
    int n = 2 + q->there[0] + q->there[1], w = CDJV_W / n, ext = n == 4 ? 69 : 92, x = 0, full; uint16_t *ring = c->ring;
    const uint8_t *side = q->hands.side; uint8_t order[4]; int m = 0;
    for (int i = 2; i < 4; i++) if (!side[i]) order[m++] = (uint8_t)i;                      /* each hand's decks on its side, decks 1 and 2 in the middle */
    order[m++] = 0; order[m++] = 1;
    for (int i = 2; i < 4; i++) if (side[i]) order[m++] = (uint8_t)i;
    uint32_t set = (uint32_t)(1 | q->there[0] << 1 | q->there[1] << 2 | side[2] << 3 | side[3] << 4);
    full = p->magic != MAGIC || p->set != set;
    c->nrects = 0; c->px_new = c->px_drawn = 0;
    if (full) {
        memset(p, 0, sizeof *p); p->magic = MAGIC; p->set = set;
        cv_rect(&all, 0, 0, CDJV_W, CDJV_H, T_BG); dk_changed(c, 0, 0, CDJV_W, CDJV_H);
    }
    for (int r = 0; r < 4; r++) {
        int i = order[r];
        if (i >= 2 && !q->there[i - 2]) continue;
        if (full && x) cv_rect(&all, i == 1 ? x - 2 : x - 1, 0, i == 1 ? 4 : 1, LOW, i == 1 ? T_EDGE : T_BARLINE);
        column_draw(c, &p->col[i], ring, s, q, i, x + 3, w - 7, ext, full);
        ring += LEN * ext; x += w;
    }
    dk_bottom(s, q, c, &p->fx, p->keys, full);
    return (int)c->nrects;
}
