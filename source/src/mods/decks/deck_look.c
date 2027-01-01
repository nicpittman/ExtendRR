/* deck_look.c -- ExtendRR: CDJ View with three or four decks, the parts of its rows and its columns (deck_look.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <string.h>
#include "../../platform/bpm.h"
#include "deck_look.h"

void dk_changed(struct cdjv_canvas *c, int x, int y, int w, int h) { cdjv_changed(c, (struct cdjv_rect){ (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h }); }
const struct cdjv_deck *dk_deck(const struct cdjv_state *s, const struct dk_scene *q, int i) { return i < 2 ? &s->deck[i] : &q->song[i]; }

void dk_hands(struct dk_scene *q, const uint8_t side[2], const int fader[2])
{
    struct cdjv_hands *h = &q->hands;
    for (int i = 0; i < 4; i++) { h->side[i] = i < 2 ? (uint8_t)i : side[i - 2]; h->level[i] = -1; }
    for (int s = 0; s < 2; s++) {
        h->hand[s] = (int8_t)(q->view[s] == DR_OWN ? s : 2 + q->view[s]); h->fader[s] = (int8_t)(q->on[s] == DR_OWN ? s : 2 + q->on[s]);
        h->level[h->fader[s]] = (int16_t)fader[s];
    }
}

/* ------------------------------ what a head says ------------------------------ */
static int last_seconds(const struct cdjv_deck *k)                       /* flashes as CDJ View's own title does */
{
    uint32_t left = k->total_ms - k->elapsed_ms;
    return k->loaded && k->have & CDJV_ELAPSED && k->have & CDJV_TOTAL && k->total_ms >= k->elapsed_ms && left < 30000 && k->playing && (left / (left < 15000 ? 250 : 500) & 1);
}
void dk_head_of(const struct cdjv_state *s, const struct dk_scene *q, int i, struct dk_head *v)
{
    int x = i - 2, own = i < 2;
    const struct cdjv_deck *k = dk_deck(s, q, i);
    char tenth; memset(v, 0, sizeof *v);
    v->n = (uint8_t)(i + 1); v->bar = -1;
    v->fader = (int8_t)(own ? q->on[i] == DR_OWN ? i : -1 : dk_fader_of(q, x));
    v->level = i == 2 && q->cross ? (int16_t)(q->cross - 1) : q->hands.level[i] < 0 ? 0 : q->hands.level[i];
    v->cross = (uint8_t)(i == 2 && q->cross ? 1 + v->level / 10 : 0); v->silent = (uint8_t)(!own && q->silent);
    v->solid = own ? q->view[i] == DR_OWN : q->view[0] == x || q->view[1] == x;
    v->active = s->active && q->view[s->active - 1 & 1] == (own ? DR_OWN : x) && (!own || s->active == i + 1);      /* DECK 1/2 stands on that side, and this is the song its keys work */
    v->how = !k->loaded || !k->playing ? WAVE_STANDS : v->level > DR_ZERO ? WAVE_HEARD : WAVE_CUED;
    v->play = !k->loaded || !(k->have & CDJV_PLAY) || !(k->have & CDJV_TOTAL) ? 0 : k->playing ? 2 : 1;
    v->red = (uint8_t)last_seconds(k); v->fits = q->fits[i]; v->flac = (uint8_t)cdjv_file_on(s, k);
    dk_clock(v->time, k, &tenth); v->tenth = (uint8_t)tenth;
    if (k->have & CDJV_KEY) snprintf(v->key, sizeof v->key, "%.8s", k->key);
    if (k->have & CDJV_BPM) snprintf(v->bpm, sizeof v->bpm, BPM1_F, BPM1(k->bpm_x100));
    if (k->have & CDJV_PITCH) {
        int p = k->pitch_x100, a = p < 0 ? -p : p;
        snprintf(v->pitch, sizeof v->pitch, "%c%d.%02d%%", p < 0 ? '-' : '+', a / 100 % 1000, a % 100);
    }
    if (own) {
        v->master = k->have & CDJV_MASTER && k->master; v->sync = k->have & CDJV_SYNC && k->sync; v->slip = k->have & CDJV_SLIP && k->slipping;
        if (k->have & CDJV_LOOP && k->loop_active) {
            unsigned b = k->have & CDJV_LOOP_BEATS ? k->loop_beats_x32 : 0;
            snprintf(v->loop, sizeof v->loop, b >= 32 ? "LOOP %u" : b ? "LOOP 1/%u" : "LOOP", b >= 32 ? b / 32 % 1000 : b ? 32 / b : 0);
        }
        if (k->have & CDJV_MSG && k->msg[0]) { snprintf(v->word, sizeof v->word, "%s", k->msg); v->msg = 1; v->care = DK_CARE; v->bad = k->msg_bad; }
        else if (q->on[i] != DR_OWN) snprintf(v->word, sizeof v->word, "NOT ON A FADER");
        return;
    }
    v->care = (uint8_t)dk_status(q, x, v->word, sizeof v->word);
    v->phones = v->fader < 0 && k->playing && !q->silent;
    if (v->fader < 0 && q->next == x && q->there[!x] && v->care == DK_GOOD) snprintf(v->word, sizeof v->word, "NEXT, IN TIME");
    for (int side = 0; side < 2; side++) {
        const struct dh_box *b = &q->box[side];
        if (b->song != x || !b->say[0] || v->strong) continue;
        memcpy(v->say, b->say, sizeof v->say); memcpy(v->sub, b->sub, sizeof v->sub); v->strong = b->strong; v->bar = b->bar;
    }
}
void dk_names(const struct cdjv_state *s, const struct cdjv_deck *k, struct dk_head *v, int font, int title_w, int artist_w)
{
    if (!k->loaded || !(k->have & CDJV_TITLE) || !k->title || !cv_fit(v->title, sizeof v->title, k->title, 200, font, title_w)) snprintf(v->title, sizeof v->title, k->loaded ? "NO TITLE" : v->n < 3 && !k->loading ? "NO SONG" : "LOADING");
    if (artist_w && k->loaded && k->have & CDJV_ARTIST && k->artist && !cv_fit(v->artist, sizeof v->artist, k->artist, 200, T_S, artist_w)) v->artist[0] = 0;
}

int dk_only_time(const struct dk_head *a, const struct dk_head *b)
{
    struct dk_head c = *a;
    if (!a->tenth != !b->tenth) return 0;
    memcpy(c.time, b->time, sizeof c.time); c.tenth = b->tenth;
    return !memcmp(&c, b, sizeof c);
}

/* ------------------------------ its parts ------------------------------ */
int dk_time(struct cv *v, int x, int y, int font, const struct dk_head *d)
{
    uint16_t c = d->how == WAVE_HEARD || d->solid ? T_TEXT : T_DIM; char t[3] = { '.', (char)d->tenth, 0 };
    if (v) cv_text(v, x, y, d->time, font, c);
    x += cv_text_w(d->time, font) + 1;
    if (!d->tenth) return x;
    if (v) cv_text(v, x, y + cv_text_h(font) - cv_text_h(T_S), t, T_S, c);
    return x + cv_text_w(t, T_S);
}
void dk_number(struct cv *v, int x, int y, int w, int h, const struct dk_head *d)
{
    uint16_t c = dk_deck_color(d->n - 1); char t[2] = { (char)('0' + d->n), 0 };
    if (xrr_deck_set == DECK_NEUTRAL) {                          /* as CDJ View's: light = it plays, slate = on this side of the picture */
        uint16_t ink, g = xrr_deck_tile(d->n - 1, d->play == 2 ? TILE_PLAYS : d->solid ? TILE_USE : TILE_OTHER, &ink);
        cv_rect(v, x, y, w, h, g); if (d->active) cv_chosen(v, x, y, w, h);
        cv_text_mid(v, x, y, w, h, t, T_KEY, ink);
        return;
    }
    cv_rect(v, x, y, w, h, d->solid ? c : cv_mix(T_BG, c, 31));
    if (!d->solid) { cv_frame(v, x, y, w, h, cv_mix(T_BG, c, 192)); cv_frame(v, x + 1, y + 1, w - 2, h - 2, cv_mix(T_BG, c, 192)); }
    if (d->active) cv_chosen(v, x, y, w, h);
    cv_text_mid(v, x, y, w, h, t, T_KEY, d->solid ? T_INK : c);
}
void dk_air(struct cv *v, int x, int y, int h, const struct dk_head *d)
{
    int l = h * d->level / DR_FULL;
    cv_rect(v, x, y, 5, h - l, T_PANEL); cv_rect(v, x, y + h - l, 5, l, d->silent ? dk_deck_color(d->n - 1) : T_AIR);
}
void dk_play(struct cv *v, int x, int y, int play)
{
    if (play == 2) for (int i = 0; i < 12; i++) cv_rect(v, x + i, y + i / 2, 1, 14 - 2 * (i / 2), T_OK);
    if (play == 1) { cv_rect(v, x, y, 4, 14, T_WARN); cv_rect(v, x + 8, y, 4, 14, T_WARN); }
}
void dk_phones(struct cv *v, int x, int y, uint16_t c) { for (int j = 0; j < 14; j++) for (int i = 0; i < 16; i++) if (DK_PHONES[j] & 0x8000 >> i) cv_rect(v, x + i, y + j, 1, 1, c); }
void dk_bpm(struct cv *v, int x, int y, int w, int h, int font, const struct dk_head *d)
{
    cv_rect(v, x, y, w, h, T_BG); cv_frame(v, x, y, w, h, d->master ? T_MASTER : T_EDGE);
    if (d->master) cv_chip(v, x, y, h, "MASTER", T_MASTER, 1);
    else if (d->sync) cv_chip(v, x, y, h, "SYNC", T_TEXT, 1);
    else cv_text(v, x + 8, y + (h - cv_text_h(T_S)) / 2, "BPM", T_S, T_DIM);
    cv_text(v, x + w - 7 - cv_text_w(d->bpm, font), y + (h - cv_text_h(font)) / 2, d->bpm, font, d->master ? T_MASTER : T_TEXT);
}
void dk_say(struct cv *v, int x, int y, int w, int h, const struct dk_head *d)
{
    uint16_t c = dk_deck_color(d->n - 1); int filled = d->strong && d->bar < 0;
    cv_rect(v, x, y, w, h, filled ? c : cv_mix(T_BG, c, 61));
    if (d->bar >= 0) cv_rect(v, x, y, w * d->bar / 1000, h, cv_mix(T_BG, c, 133));
    cv_text_mid(v, x, y, w, h, d->say, cv_text_w(d->say, T_S) > w - 8 ? T_CHIP : T_S, filled ? T_INK : T_TEXT);
}

/* ------------------------------ the bottom line ------------------------------ */
void dk_bottom(const struct cdjv_state *s, const struct dk_scene *q, struct cdjv_canvas *c, struct cdjv_state *last, char keys[40], int full)
{
    const struct cdjv_rect r = { 0, CDJV_H - 22, CDJV_W, 22 };
    struct cv v = { c->px, 0, r.y, CDJV_W, CDJV_H, 0 };
    if (q->foot) {
        if (!full && !strcmp(q->foot2, keys)) return;
        snprintf(keys, 40, "%.39s", q->foot2);
        cv_rect(&v, 0, r.y, r.w, r.h, T_PANEL); cv_text(&v, 10, r.y + 4, q->foot, T_S, T_WARN);
        cv_text(&v, CDJV_W - 10 - cv_text_w(q->foot2, T_S), r.y + 4, q->foot2, T_S, T_TEXT);
        if (!full) dk_changed(c, r.x, r.y, r.w, r.h);
        return;
    }
    struct cdjv_state fx; char t[40] = ""; int away = q->view[0] != DR_OWN ? 1 : q->view[1] != DR_OWN ? 2 : 0;
    memset(&fx, 0, sizeof fx);
    fx.have = s->have; fx.fx_on = s->fx_on; fx.foot_lent = s->foot_lent; memcpy(fx.fx_name, s->fx_name, sizeof fx.fx_name); memcpy(fx.cfx_name, s->cfx_name, sizeof fx.cfx_name); memcpy(fx.fx_ch, s->fx_ch, sizeof fx.fx_ch); memcpy(fx.fx_value, s->fx_value, sizeof fx.fx_value);
    memcpy(fx.readout, s->readout, sizeof fx.readout); fx.set_s = s->set_s; fx.set_len_s = s->set_len_s; fx.rec_s = s->rec_s;
    if (fx.have & (CDJV_SET | CDJV_REC) || fx.readout[0]) t[0] = 0;       /* the clock of the set stands there */
    else if (q->there[0] && q->there[1]) snprintf(t, sizeof t, "SHIFT + DECK 1/2: DECKS %s", away ? "1 AND 2" : "3 AND 4");
    else snprintf(t, sizeof t, "VINYL: DECK %d", away ? away : q->there[0] ? 3 : 4);
    if (!full && !memcmp(&fx, last, sizeof fx) && !strcmp(t, keys)) return;
    *last = fx; snprintf(keys, 40, "%s", t);
    struct cdjv_rect left = r;
    if (t[0]) {                                                 /* the effects take the room beside the words, and leave out what does not fit */
        int x = CDJV_W - 10 - cv_text_w(t, T_S); left.w = (int16_t)(x - 8);
        cv_rect(&v, left.w, r.y, r.w - left.w, r.h, T_PANEL); cv_text(&v, x, r.y + 4, t, T_S, T_DIM);
    }
    cdjv_fx_line(s, c, &left);
    if (!full) dk_changed(c, r.x, r.y, r.w, r.h);
}
