/* looks_double.c -- stills for a choice: CDJ View's DOUBLE with three and four decks as columns. Drawn with the player's own painters. Not part of the mod.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * sh tools/looks.sh <folder>. Songs, names and numbers are invented.
 */
#include "looks_kit.h"
#include "../src/mods/deckc/dc_three.h"
#include "../src/mods/deckc/dc_face.h"

enum { LYING, UPWARDS, TALL, ROWS };
static struct cdjv_state s; static struct cdjv_canvas c; static struct desk k; static struct desk_deck four[4];
static uint16_t rings[4][CDJV_WIDE_W * 160]; static struct cdjv_peaks peaks[4]; static const char *g_dir;
#define R(x, y, w, h) (struct cdjv_rect){ (int16_t)(x), (int16_t)(y), (int16_t)(w), (int16_t)(h) }

static void numbers(int i, struct desk_deck *o)
{
    const struct cdjv_deck *d = &lk[i].k; uint32_t left = d->total_ms - d->elapsed_ms; int p = d->pitch_x100, a = p < 0 ? -p : p;
    memset(o, 0, sizeof *o); o->n = (uint8_t)(i + 1); o->play = d->playing ? 2 : 1; o->master = d->master; o->level = (int16_t)(d->level * 1000 / 256);
    snprintf(o->title, sizeof o->title, "%s", d->title); snprintf(o->artist, sizeof o->artist, "%s", d->artist); snprintf(o->key, sizeof o->key, "%s", d->key);
    snprintf(o->time, sizeof o->time, "%02u:%02u", left / 60000, left / 1000 % 60); o->tenth = (char)('0' + left / 100 % 10);
    snprintf(o->bpm, sizeof o->bpm, "%u.%u", d->bpm_x100 / 100, d->bpm_x100 / 10 % 10); snprintf(o->pitch, sizeof o->pitch, "%c%d.%02d%%", p < 0 ? '-' : '+', a / 100, a % 100);
    for (int e = 0; e < 3; e++) o->eq[e] = (struct desk_ctl){ 1, 0, 500, 500 };
    o->fader = (struct desk_ctl){ 1, 0, o->level, o->level };
}
static void scene(int decks)
{
    lk_make(0, 0, 12600, 12800, 372, "Night Ferry (Extended Mix)", "Salt Harbour", "8A"); lk_make(1, 1, 12800, 12800, 334, "Glass Signal", "Mira Okonedo", "9A");
    lk_make(2, 2, 12700, 12800, 351, "Slow Harbour", "The Long Wave", "8A"); lk_make(3, 3, 12500, 12800, 390, "Velvet Static", "Paper Lanterns", "3B");
    lk_at(0, 420.3); lk_at(1, 164.3); lk_at(2, 68.36); lk_at(3, 32);
    lk[0].k.master = 1; lk[1].k.sync = lk[2].k.sync = 1; lk[2].k.level = 0; lk[3].k.level = 0; lk[3].k.playing = 0;
    lk_cue(0, CDJV_CUE_HOT, 0, 64); lk_cue(0, CDJV_CUE_HOT, 1, 432); lk_cue(1, CDJV_CUE_HOT, 0, 0); lk_cue(1, CDJV_CUE_HOT, 1, 256); lk_cue(2, CDJV_CUE_HOT, 0, 64); lk_cue(2, CDJV_CUE_HOT, 2, 192); lk_cue(0, CDJV_CUE_HOT, 2, 560); lk_cue(1, CDJV_CUE_HOT, 2, 416); lk_cue(2, CDJV_CUE_MEMORY, 0, 448); lk_cue(3, CDJV_CUE_HOT, 1, 480); lk_cue(3, CDJV_CUE_POINT, 0, 32); lk_cue(3, CDJV_CUE_HOT, 0, 96);
    memset(&s, 0, sizeof s); s.deck[0] = lk[0].k; s.deck[1] = lk[1].k; s.playhead_q8 = 84; s.extra = CDJV_X_AIR | CDJV_X_METER;
    s.have = CDJV_FX_NAME | CDJV_FX_CH | CDJV_FX_VALUE | CDJV_CFX; strcpy(s.fx_name, "ECHO"); strcpy(s.fx_ch, "MASTER"); strcpy(s.fx_value, "1/2");
    for (int i = 0; i < 4; i++) { numbers(i, &four[i]); four[i].state = i < 2 ? DS_AIR : i == 2 ? DS_PHONES : DS_READY; four[i].fits = i != 3; }
    four[2].hand = four[2].chosen = 1; four[2].cue = 1; four[0].rest = 0;
    memset(&k, 0, sizeof k); for (int i = 0; i < 3; i++) k.d[i] = four[i];
    k.left = 3; k.act = 1; snprintf(k.next, sizeof k.next, "%s", "Push the CROSSFADER right: mix in deck 3"); (void)decks;
}

/* ------------------------------ a deck's parts ------------------------------ */
static int how_of(const struct desk_deck *d) { return d->level > 0 && d->play == 2 ? WAVE_HEARD : d->play == 2 ? WAVE_CUED : WAVE_STANDS; }
static void one_of(struct cdjv_state *o, int i) { *o = s; o->layout = CDJV_DOUBLE; o->deck[i & 1] = lk[i].k; if (i) o->deck[~i & 1] = lk[0].k; else memset(&o->deck[1], 0, sizeof o->deck[1]); }
static uint32_t lanes_px;
static void lane(struct cv *v, int i, const struct lane_geom *g)
{
    static struct cdjv_state o; struct ring_key key; struct lane_view lv; uint32_t n = 0; struct cv in = *v;
    memset(&key, 0, sizeof key); one_of(&o, i); wave_peaks(&lk[i].k, &peaks[i]); lane_resolve(&o, i & 1, g, &lv); lane_ring(&o, i & 1, g, lv.first, &peaks[i], &key, rings[i], &n);
    in.x0 = g->x; in.x1 = g->x + (g->up ? 2 * g->ext : g->w); in.y0 = g->y; in.y1 = g->y + (g->up ? g->w : g->h);
    if (g->up) upright_lane(&in, g, &lv, rings[i]); else lane_draw(&in, g, &lv, rings[i]);
    lanes_px += in.n - v->n;
}
static void whole(struct cv *v, int i, struct cdjv_rect r)               /* as dc_three.c's, which is private to it */
{
    static struct cdjv_state o; static struct over_cols q; struct over_view w; const int above = r.h < 48 ? 0 : 17, ext = r.h - 8 - above, top = r.y + above, bot = top + ext, how = how_of(&four[i]); const struct cdjv_rect cols = R(0, 0, r.w, ext + OVER_FRAME);          /* low: the letters stand over the peaks */
    memset(&q, 0, sizeof q); one_of(&o, i); wave_peaks(&lk[i].k, &peaks[i]); over_resolve(&o, i & 1, &cols, &peaks[i], &q, &w); int px = w.pos == 0xffff ? 0 : w.pos;
    cv_rect(v, r.x, r.y, r.w, r.h, T_BG); cv_rect(v, r.x, top, r.w, ext, T_LANE);
    for (int x = 0; x < r.w; x++) over_stack(v, &q, x, r.x + x, bot, 0, how, x < px);
    cv_rect(v, r.x, bot + 1, px, 2, T_EDGE); cv_rect(v, r.x + px, bot + 1, r.w - px, 2, T_TEXT);
    for (uint32_t ms = 60000; ms < w.len_ms; ms += 60000) cv_rect(v, r.x + (int)(ms * (uint64_t)r.w / w.len_ms), bot + 4, 1, 3, T_EDGE);
    over_lines(v, r.x, top, bot, &w); cv_rect(v, r.x + px - 1, top, 4, ext, T_BG); cv_rect(v, r.x + px, top, 2, ext + 3, T_HEAD); over_marks(v, r.x, r.w, top, bot, 8, &w, r.y, above ? 16 : 12);
}
static void meter(struct cv *v, int i, struct cdjv_rect r)
{
    static struct cdjv_state o; struct meter_view m; struct cv in = { v->px, r.x, r.y, r.x + r.w, r.y + r.h, 0 };
    one_of(&o, i); meter_resolve(&o, i & 1, &r, &m); meter_draw(&in, &r, &m, i & 1);
}
static void right(struct cv *v, int x, int y, const char *t, int f, uint16_t col) { cv_text(v, x - cv_text_w(t, f), y, t, f, col); }
static void head(struct cv *v, int x, int w, int tab, int h, const struct desk_deck *d, int artist)          /* number, on air, title, state */
{
    face_tab(v, x, 0, tab, h, d);
    cv_rect(v, x + tab + 1, 0, 4, h, F_REST); int l = h * d->level / 1000; cv_rect(v, x + tab + 1, h - l, 4, l, T_AIR);
    face_title(v, x + tab + 7, 0, w - tab - 7, 23, d);
    int sx = face_state(v, x + w, h - 18, 18, d); char t[56];
    if (artist && cv_fit(t, sizeof t, d->artist, 200, T_S, sx - x - tab - 18) >= 0) cv_text(v, x + tab + 12, h - 16, t, T_S, T_DIM);
}
static void bpm(struct cv *v, int x, int y, int w, int h, int f, const struct desk_deck *d, int sync)          /* the word on the left, the digits on the right; as DOUBLE's with two */
{
    uint16_t col = d->master ? T_MASTER : F_FRAME;
    face_cell(v, x, y, w, h, T_BG); if (d->master) cv_frame(v, x, y, w, h, col);
    if (w - cv_text_w(d->bpm, f) < 60) {
        cv_text_mid(v, x, y, w, h - 14, d->bpm, f, d->master ? T_MASTER : T_TEXT);
        if (d->master || sync) cv_rect(v, x + 1, y + h - 14, w - 2, 13, d->master ? T_MASTER : T_TEXT);
        cv_text_mid(v, x, y + h - 14, w, 14, d->master ? "MASTER" : sync ? "SYNC" : "BPM", T_CHIP, d->master || sync ? T_INK : T_DIM); return;
    }
    if (d->master || sync) cv_chip(v, x, y, 16, d->master ? "MASTER" : "SYNC", d->master ? T_MASTER : T_TEXT, 1); else cv_text(v, x + 7, y + 4, "BPM", T_CHIP, T_DIM);
    right(v, x + w - 7, y + (h - cv_text_h(f)) / 2, d->bpm, f, d->master ? T_MASTER : T_TEXT);
}
static void small_mixer(struct cv *v, int x, int y, int w, const struct desk_deck *d)          /* face_small() for any number of decks */
{
    static const char *const N[] = { "HI", "MID", "LOW" }; int cell = w < 220 ? 34 : 38, fx = x + 3 * cell + 4, fw = w - 3 * cell - 4 - 24;
    for (int i = 0; i < 3; i++) {
        int bx = x + i * cell, m = bx + 14; cv_text(v, bx, y, N[i], T_CHIP, T_TEXT); cv_rect(v, bx, y + 17, 28, 8, F_REST); cv_rect(v, m, y + 15, 1, 12, T_EDGE); cv_rect(v, m - 1, y + 16, 3, 10, T_TEXT);
    }
    int l = fw * d->level / 1000; cv_text(v, fx, y, "VOL", T_CHIP, T_TEXT); cv_rect(v, fx, y + 17, fw, 8, F_REST); cv_rect(v, fx, y + 19, l, 4, T_AIR); cv_rect(v, fx + (l > fw - 3 ? fw - 3 : l), y + 15, 3, 12, T_TEXT);
    face_cue(v, x + w - 17, y + 13, d);
}
static void info(struct cv *v, int x, int y, int w, const struct desk_deck *d, int with)          /* tempo, range, Q, MT, key. with: how many of them */
{
    cv_text(v, x, y, d->pitch, T_S, T_DIM); right(v, x + w, y - 2, d->key, T_M, d->fits ? T_OK : T_TEXT);
    if (with < 2) return;
    int a = x + 70; cv_rect(v, a, y - 1, 31, 16, T_PANEL); cv_text(v, a + 14, y + 2, "10", T_CHIP, T_TEXT); cv_rect(v, a + 3, y + 5, 8, 2, T_TEXT); cv_rect(v, a + 6, y + 2, 2, 8, T_TEXT); cv_rect(v, a + 3, y + 11, 8, 2, T_TEXT);
    cv_chip(v, a + 38, y - 1, 16, "Q", T_MEM, 0); cv_chip(v, a + 60, y - 1, 16, "MT", T_MEM, 0);
}
static struct lane_geom up_geom(int x, int y, int w, int h) { struct lane_geom g; const struct cdjv_rect r = R(x, y, w, h); upright_geometry(&g, &r, s.playhead_q8, 1, 0); return g; }
static struct lane_geom ly_geom(int x, int y, int w, int h, int thin)
{
    struct lane_geom g; const struct cdjv_rect r = R(x, y, w, h); lane_geometry(&g, &r, s.playhead_q8, thin);
    if (!thin) { g.gut = 9; g.ext = (h - LANE_RAIL - 2 * g.gut + 1) / 2; }          /* TALL goes past CDJV_EXT_MAX */
    g.thin = 0; return g;
}
static void column(struct cv *v, int i, int n, int kind)
{
    const struct desk_deck *d = &four[i]; const int w = n == 3 ? 262 : 196, x = n == 3 ? 1 + i * 268 : 2 + i * 200, sync = i == 1 || i == 2; struct lane_geom g;
    if (kind == TALL) {                   /* a high waveform; below it only what one looks for while mixing, large */
        head(v, x, w, n == 3 ? 40 : 36, 44, d, 0); meter(v, i, R(x, 48, w, 10));
        g = ly_geom(x, 60, w, 224, 0); g.how = how_of(d); lane(v, i, &g);
        face_play(v, x + 2, 302, d->play); face_time(v, x + 22, 294, n == 3 ? T_BIG2 : T_BIG, d);
        bpm(v, x, 336, w, 40, n == 3 ? T_BIG : T_KEY, d, sync); cv_text(v, x + 8, 358, d->key, T_S, d->fits ? T_OK : T_TEXT);
        whole(v, i, R(x, 382, w, 50)); return;
    }
    head(v, x, w, n == 3 ? 40 : 36, 44, d, n == 3); 
    int y = 48, low;
    if (kind == LYING) { meter(v, i, R(x, y, w, 10)); g = ly_geom(x, y + 14, w, n == 3 ? 188 : 164, 0); low = y + 14 + g.h + 8; }
    else { g = up_geom(x, y, w, n == 3 ? 204 : 180); low = y + g.w + 6; }
    g.how = how_of(d); lane(v, i, &g);
    if (n == 3) {
        face_time(v, x + 2, low + 6, T_BIG, d); bpm(v, x + w - 104, low, 104, 46, T_KEY, d, sync);
        face_play(v, x + 2, low + 52, d->play); info(v, x + 22, low + 52, w - 24, d, 2);
        whole(v, i, R(x, low + 74, w, 56)); face_small(v, x, low + 138, w, d);
    } else {
        face_play(v, x + 2, low + 9, d->play); face_time(v, x + 22, low + 1, T_BIG, d);
        bpm(v, x, low + 38, w, 34, T_KEY, d, sync); info(v, x + 2, low + 79, w - 4, d, 1);
        whole(v, i, R(x, low + 99, w, 52)); small_mixer(v, x, low + 158, w, d);
    }
}
static void rows4(struct cv *v)                                           /* today's way with a fourth one: four rows, four panels */
{
    for (int i = 0; i < 4; i++) {
        const struct desk_deck *d = &four[i]; const int x = 2 + i * 200, w = 196, y = 228; struct lane_geom g = ly_geom(44, i * 56, 756, 55, 1); g.how = how_of(d);
        face_tab(v, 0, i * 56, 40, 54, d); lane(v, i, &g);
        face_tab(v, x, y, 34, 26, d); face_title(v, x + 34, y, w - 34, 26, d); face_state(v, x + w, y + 30, 18, d); face_play(v, x + 2, y + 32, d->play);
        face_time(v, x + 2, y + 54, T_BIG, d); bpm(v, x, y + 91, w, 34, T_KEY, d, i == 1 || i == 2); info(v, x + 2, y + 130, w - 4, d, 1);
        whole(v, i, R(x, y + 149, w, 24)); small_mixer(v, x, y + 175, w, d);
    }
}
static void foot(struct cv *v, int n)
{
    const struct cdjv_rect r = R(0, 458, CDJV_W, 22);
    if (n == 3) face_next(v, 0, 434, CDJV_W, 22, &k); else { struct desk q = k; snprintf(q.next, sizeof q.next, "Deck 3 plays in the headphones, deck 4 is ready"); q.d[2].cue = 1; face_next(v, 0, 434, CDJV_W, 22, &q); }
    struct cdjv_state f; memset(&f, 0, sizeof f); f.have = s.have; memcpy(f.fx_name, s.fx_name, sizeof f.fx_name); memcpy(f.fx_ch, s.fx_ch, sizeof f.fx_ch); memcpy(f.fx_value, s.fx_value, sizeof f.fx_value); cdjv_fx_line(&f, &c, &r);
}
/* 10 s of play at 20 pictures a second, today's view: what a picture writes, for the comparison */
static void today_cost(void)
{
    uint64_t drawn = 0, anew = 0; s.layout = CDJV_DOUBLE; lk_zoom(&s, CDJV_LANE_W, 4, 12800); memset(c.priv, 0, sizeof c.priv); three_draw(&s, &lk[2].k, &k, 0, &c); uint32_t first = c.px_drawn;
    for (int f = 0; f < 200; f++) {
        for (int i = 0; i < 3; i++) { struct cdjv_deck *d = i < 2 ? &s.deck[i] : &lk[2].k; d->pos_smp += (uint32_t)(2205ull * d->bpm_x100 / d->bpm_own_x100); d->elapsed_ms = (uint32_t)((uint64_t)d->pos_smp * 10 / 441); }
        s.share = lane_share(&s, 0); three_draw(&s, &lk[2].k, &k, 0, &c); drawn += c.px_drawn; anew += c.px_new;
    }
    printf("today, 3 decks, playing: %llu pixels written a picture, %llu of them new waveform; the first picture %u\n", (unsigned long long)(drawn / 200), (unsigned long long)(anew / 200), first); scene(3);
}
static void picture(const char *name, int n, int kind, unsigned bars)
{
    struct cv v = { c.px, 0, 0, CDJV_W, CDJV_H, 0 }; const unsigned w = kind == ROWS ? CDJV_LANE_W : kind == UPWARDS ? n == 3 ? 204 : 180 : n == 3 ? 262 : 196;
    lk_zoom(&s, w, bars, 12800); memset(c.px, 0, sizeof c.px);
    if (kind == ROWS && n == 3) { s.layout = CDJV_DOUBLE; memset(c.priv, 0, sizeof c.priv); three_draw(&s, &lk[2].k, &k, 0, &c); }
    else if (kind == ROWS) rows4(&v);
    else for (int i = 0; i < n; i++) { if (i) cv_rect(&v, n == 3 ? i * 268 - 3 : i * 200 - 1, 0, n == 3 ? 1 : 2, 432, F_LINE); column(&v, i, n, kind); }
    if (!(kind == ROWS && n == 3)) { v.x0 = 0; foot(&v, n); }
    printf("  its waveforms: %u pixels a picture; ", lanes_px); lanes_px = 0;
    unsigned seen = kind == ROWS ? 756 : w; printf("%-28s %3u columns, a bar %2u: %.1f beats, %.1f of them to come; a beat %.0f columns, one column %.0f ms\n", name, seen, s.bar_px, seen * 4.0 / s.bar_px, seen * 4.0 / s.bar_px * (256 - 84) / 256, s.bar_px / 4.0, 60000 / 128.0 / (s.bar_px / 4.0));
    lk_save(g_dir, name, c.px);
}
int main(int argc, char **a)
{
    if (argc < 2) return 1;
    g_dir = a[1]; scene(3); today_cost();
    picture("3-today-rows", 3, ROWS, 4); picture("3-A-columns", 3, LYING, 4); picture("3-B-columns-upwards", 3, UPWARDS, 4); picture("3-C-columns-tall", 3, TALL, 4);
    picture("4-today-rows", 4, ROWS, 4); picture("4-A-columns", 4, LYING, 4); picture("4-B-columns-upwards", 4, UPWARDS, 4); picture("4-C-columns-tall", 4, TALL, 4);
    return 0;
}
