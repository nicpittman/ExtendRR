/* looks_radio.c -- stills for a choice: Radio's PLAYER view in two variants, MINIMISED, and FLOATING at three places. Drawn with the player's own
 * painters. Not part of the mod. sh tools/looks.sh radio <folder>. Songs, names and numbers are invented.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "looks_kit.h"
#include "../src/ui/ui.h"
#include "../src/mods/automix/automix_int.h"
#include "../src/mods/radio/radio_card.h"
#include "../src/mods/deckc/dc_face.h"
void looks_window(const struct am_win *w, int wide, uint16_t *px, int x, int y);
void looks_line(const radio_card *c, uint16_t *px);

enum { FAR_OFF, BEFORE, MIXING, YOURS, MOMENTS };                       /* most of the time; 4 bars before; in the mix; a hand took all of it */
enum { IN_AT = 576, IN2 = 32, SWAP = 32, OUT = 64 };                      /* beats: the mix begins at 576 of song 1 with beat 32 of song 2; the basses change after 8 bars, song 1 is out after 16 */
static struct cdjv_state s; static struct cdjv_canvas c; static uint16_t out[CDJV_W * CDJV_H]; static const char *g_dir;
static uint16_t ring_a[CDJV_WIDE_W * 160], ring_b[CDJV_WIDE_W * 160]; static struct cdjv_peaks peaks[2];
static double now1;                                                       /* song 1's beat */
struct mix { int now[2][4], knob[2][4]; uint8_t up[2], down[2], mine; };  /* HI MID LOW VOL, 0 .. 1000 */
#define R(x, y, w, h) (struct cdjv_rect){ (int16_t)(x), (int16_t)(y), (int16_t)(w), (int16_t)(h) }

static void mark(struct cdjv_deck *k, int n, const char *t, double beat) { snprintf(k->plan, sizeof k->plan, "%s", t); k->plan_smp = lk_smp(&lk[n], beat); }
static struct mix scene(int moment)
{
    struct mix m = { { { 500, 500, 500, 1000 }, { 500, 500, 500, 1000 } }, { { 500, 500, 500, 1000 }, { 500, 500, 500, 1000 } }, { 0, 0 }, { 0, 0 }, 0 };
    lk_make(0, 4, 12600, 12800, 372, "Night Ferry (Extended Mix)", "Salt Harbour", "8A"); lk_make(1, 5, 12800, 12800, 334, "Glass Signal", "Mira Okonedo", "9A");
    now1 = moment == FAR_OFF ? IN_AT - 180 + .3 : moment == BEFORE ? IN_AT - 16 + .3 : moment == MIXING ? IN_AT + 16.3 : IN_AT + 24.3;
    lk_at(0, now1); lk_at(1, moment <= BEFORE ? IN2 : IN2 + now1 - IN_AT);
    lk_cue(0, CDJV_CUE_HOT, 0, 64); lk_cue(0, CDJV_CUE_HOT, 1, 288); lk_cue(1, CDJV_CUE_POINT, 0, 0); lk_cue(1, CDJV_CUE_HOT, 0, 192);
    lk[0].k.master = 1; lk[1].k.sync = 1; if (moment <= BEFORE) lk[1].k.playing = 0;
    memset(&s, 0, sizeof s); s.deck[0] = lk[0].k; s.deck[1] = lk[1].k; s.playhead_q8 = 84; s.extra = CDJV_X_AIR | CDJV_X_METER; s.active = 1; s.layout = CDJV_STACKED; s.foot_lent = 1;
    s.have = CDJV_FX_NAME | CDJV_FX_CH | CDJV_FX_VALUE | CDJV_CFX; strcpy(s.fx_name, "ECHO"); strcpy(s.fx_ch, "MASTER"); strcpy(s.fx_value, "1/2");
    if (moment <= BEFORE) { mark(&s.deck[0], 0, "MIX", IN_AT); mark(&s.deck[1], 1, "IN", IN2); m.now[1][3] = m.now[1][2] = 0; }
    if (moment == MIXING) { mark(&s.deck[0], 0, "OUT", IN_AT + OUT); mark(&s.deck[1], 1, "BASS", IN2 + SWAP); m.now[1][3] = 640; m.now[1][2] = 0; m.up[1] = 8; m.now[0][1] = 420; m.down[0] = 2; }
    if (moment == YOURS) { m.knob[0][3] = m.now[0][3] = 820; m.knob[1][3] = m.now[1][3] = 700; m.knob[1][2] = m.now[1][2] = 120; m.knob[0][2] = m.now[0][2] = 500; m.mine = 15; }
    return m;
}
/* the usual STACKED picture, by CDJ View itself, at its usual zoom */
static void stacked(void) { lk_zoom(&s, (unsigned)cdjv_lane_length(CDJV_STACKED), 8, 12800); cdjv_reset(&c); cdjv_draw(&s, &c); memcpy(out, c.px, sizeof out); }
static void rows(int from, int n, int to) { memcpy(out + to * CDJV_W, c.px + from * CDJV_W, (size_t)n * CDJV_W * 2); }

/* ------------------------------ parts ------------------------------ */
#define UI(x, y, f, t, c, g) ui_text(&(ui_surface){ out, CDJV_W, CDJV_H }, x, y, f, t, c, g)          /* the letters of the menu: the large ones of CDJ View have no small letters */
static void right(struct cv *v, int x, int y, const char *t, int f, uint16_t col) { cv_text(v, x - cv_text_w(t, f), y, t, f, col); }
static uint32_t lanes_px;
static void lane(struct cv *v, int d, struct lane_geom *g, struct lane_view *lv, uint16_t *ring)
{
    struct ring_key key; uint32_t n = 0; struct cv in = *v; memset(&key, 0, sizeof key);
    g->how = s.deck[d].playing ? WAVE_HEARD : WAVE_STANDS; wave_peaks(&s.deck[d], &peaks[d]); lane_resolve(&s, d, g, lv); lane_ring(&s, d, g, lv->first, &peaks[d], &key, ring, &n);
    in.x0 = g->x; in.x1 = g->x + g->w; in.y0 = g->y; in.y1 = g->y + g->h; lane_draw(&in, g, lv, ring); lanes_px += in.n - v->n;
}
static void whole(struct cv *v, int d, struct cdjv_rect r)
{
    static struct over_cols q; struct over_view w; const struct cdjv_rect cols = R(0, 0, r.w, r.h - 8 + OVER_FRAME); int how = s.deck[d].playing ? WAVE_HEARD : WAVE_STANDS, ext = r.h - 8, bot = r.y + ext;
    memset(&q, 0, sizeof q); wave_peaks(&s.deck[d], &peaks[d]); over_resolve(&s, d, &cols, &peaks[d], &q, &w); int px = w.pos == 0xffff ? 0 : w.pos;
    cv_rect(v, r.x, r.y, r.w, r.h, T_BG); cv_rect(v, r.x, r.y, r.w, ext, T_LANE);
    for (int x = 0; x < r.w; x++) over_stack(v, &q, x, r.x + x, bot, 0, how, x < px);
    cv_rect(v, r.x, bot + 1, px, 2, T_EDGE); cv_rect(v, r.x + px, bot + 1, r.w - px, 2, T_TEXT);
    for (uint32_t ms = 60000; ms < w.len_ms; ms += 60000) cv_rect(v, r.x + (int)(ms * (uint64_t)r.w / w.len_ms), bot + 4, 1, 3, T_EDGE);
    over_lines(v, r.x, r.y, bot, &w); plan_over(v, &r, r.y, ext, &w.plan); cv_rect(v, r.x + px - 1, r.y, 4, ext, T_BG); cv_rect(v, r.x + px, r.y, 2, ext + 3, T_HEAD);
    over_marks(v, r.x, r.w, r.y, bot, 8, &w, r.y, 12);          /* 22 rows of peaks: the letters stand over them */
}
/* who mixes: two cells, one of them lit, and the other one says how to get there. Green: Radio runs; light: it is yours */
static int who(struct cv *v, int x, int y, int h, int radio, uint16_t ground)
{
    static const char *const W[] = { "RADIO", "MANUAL" }, *const HOW[2][2] = { { "PUSH", "YOU MIX" }, { "IT MIXES", "HOLD SHIFT + SYNC" } }; const int w[2] = { 84, 152 };
    for (int i = 0; i < 2; x += w[i++]) {
        int on = i == !radio; cv_rect(v, x, y, w[i], h, on ? i ? F_LIGHT : T_OK : ground); if (!on) cv_frame(v, x, y, w[i], h, F_FRAME);
        cv_text_mid(v, x, y + 1, w[i], h / 2 + 3, W[i], T_M, on ? T_INK : T_TEXT); cv_text_mid(v, x, y + h / 2 + 3, w[i], h / 2 - 4, HOW[radio][i], T_CHIP, on ? T_INK : T_DIM);
    }
    return x;
}
static void arrow(struct cv *v, int x, int y, int up, uint16_t col) { for (int i = 0; i < 6; i++) cv_rect(v, x - i - 1, up ? y + i : y + 5 - i, 2 * i + 2, 1, col); }
/* a pair for each knob, deck 1 beside deck 2: filled = what is heard; the frame's line = where the knob really stands. step: pair to pair */
static void mixers(struct cv *v, int x, int y, int h, int step, int say, const struct mix *m)          /* say: the row of its sentence, from y */
{
    static const char *const N[] = { "HI", "MID", "LOW", "VOL" }; cv_text_mid(v, x, y + say, 4 * step - 11, 11, m->mine ? "ALL YOURS" : "MOVE ONE: IT IS YOURS", T_CHIP, T_TEXT); const int bw = (step - 14) / 2;
    for (int i = 0; i < 4; i++) for (int d = 0; d < 2; d++) {
        int bx = x + i * step + d * (bw + 3), now = h * m->now[d][i] / 1000, knob = h * m->knob[d][i] / 1000, up = m->up[d] >> i & 1, down = m->down[d] >> i & 1; char t[2] = { (char)('1' + d), 0 };
        cv_rect(v, bx, y, bw, h, T_BG); cv_rect(v, bx, y + h - now, bw, now, up || down ? T_TEXT : F_FRAME); cv_frame(v, bx, y, bw, h, F_LINE);
        cv_rect(v, bx - 1, y + h - (knob > h - 1 ? h - 1 : knob) - 1, bw + 2, 3, T_BG); cv_rect(v, bx - 1, y + h - (knob > h - 1 ? h - 1 : knob), bw + 2, 2, T_TEXT);
        if (up || down) arrow(v, bx + bw / 2, y - 8, up, T_TEXT);
        cv_text_mid(v, bx, y + h + 4, bw, 11, t, T_CHIP, up || down ? T_TEXT : T_DIM);
        if (d) cv_text_mid(v, x + i * step, y + h + 17, 2 * bw + 3, 11, N[i], T_CHIP, T_TEXT);
        (void)0;
    }
}
/* the plan as a line in bars: from now to where song 1 is out, with the marks of the waveforms on it */
static void flag(struct cv *v, int x, int y, const char *t) { int w = cv_text_w(t, T_CHIP) + 8; cv_rect(v, x - 1, y - 1, w + 2, 19, T_BG); cv_frame(v, x, y, w, 17, T_TEXT); cv_text_mid(v, x, y, w, 17, t, T_CHIP, T_TEXT); }
static void plan_line(struct cv *v, int x, int y, int w, double from, double to)          /* from, to: beats of song 1 */
{
#define AT(b) (x + (int)(w * ((b) - from) / (to - from)))
    int a = AT(IN_AT) < x ? x : AT(IN_AT), b = AT(IN_AT + SWAP), e = AT(IN_AT + OUT), n = AT(now1); char t[12];
    cv_rect(v, x, y, e - x, 9, F_FRAME); cv_rect(v, x, y + 11, w, 9, F_REST); cv_rect(v, a, y + 11, b - a, 9, F_LINE); cv_rect(v, b, y + 11, x + w - b, 9, F_LIGHT); cv_rect(v, e, y, x + w - e, 9, F_REST);
    cv_text(v, x - 16, y - 1, "1", T_CHIP, T_TEXT); cv_text(v, x - 16, y + 10, "2", T_CHIP, T_TEXT);
    const struct { int x; const char *t; int beat; } M[] = { { a, "MIX", IN_AT }, { b, "BASS", IN_AT + SWAP }, { e, "OUT", IN_AT + OUT } };
    for (int i = 0; i < 3; i++) {
        if (M[i].x <= n) continue;
        for (int q = y - 4; q < y + 24; q += 6) cv_rect(v, M[i].x, q, 2, 4, T_TEXT);
        flag(v, M[i].x, y + 23, M[i].t); snprintf(t, sizeof t, "%d BARS", (int)ceil((M[i].beat - now1) / 4)); cv_text(v, M[i].x + cv_text_w(M[i].t, T_CHIP) + 13, y + 26, t, T_CHIP, T_DIM);
    }
    cv_rect(v, n - 2, y - 5, 6, 30, T_BG); cv_rect(v, n, y - 5, 2, 30, T_HEAD);
}
/* what the knob chooses, while there is time for it: the window's own row */
static void chips(int x, int y)
{
    static const char *const T[] = { "MIX NOW", "WAIT", "OTHER SONG", "NEXT SONG: RADIO", "SETTINGS" }; const ui_surface o = { out, CDJV_W, CDJV_H };
    for (int i = 0; i < 5; i++) { int w = ui_text_w(&UI_S, T[i]) + 12, on = i == 1; if (on) ui_block(&o, x, y, w, 19, UI_CYAN, T_PANEL); else ui_ring(&o, x, y, w, 19, UI_GREY, T_PANEL); ui_text(&o, x + 6, y + 5, &UI_S, T[i], on ? UI_BLACK : UI_WHITE, on ? UI_CYAN : T_PANEL); x += w + 6; }
}
static const char *const HEAD[] = { "MIXES IN 1:24", "MIXES IN 4 BARS", "BASS SWAPS IN 4 BARS", "YOU MIX" };

/* ------------------------------ A: the band, between the two players of STACKED ------------------------------ */
static void marks(struct cv *v, int d, const struct lane_geom *g, const struct cdjv_rect *all, int moment)          /* all of them, on the song they belong to */
{
    static const struct { int beat; const char *t; } M[2][2] = { { { IN_AT, "MIX" }, { IN_AT + OUT, "OUT" } }, { { IN2, "IN" }, { IN2 + SWAP, "BASS" } } };
    const double now = d ? IN2 + (moment <= BEFORE ? 0 : now1 - IN_AT) : now1;
    for (int i = 0; i < 2 && moment != YOURS; i++) {
        struct plan_mark m; struct cv in = *v; double x = g->head + (M[d][i].beat - now) * s.bar_px / 4.0; if (M[d][i].beat < now) continue;
        snprintf(m.t, sizeof m.t, "%s", M[d][i].t); m.x = (int16_t)x; in.x0 = g->x; in.x1 = g->x + g->w; if (x < g->w && !(d && !i && moment <= BEFORE && 0)) plan_lane(&in, g, &m);
        m.x = (int16_t)((lk_smp(&lk[d], M[d][i].beat) / 44.1) * all->w / lk[d].k.total_ms); if (i || !d) plan_over(v, all, all->y, all->h - 8, &m);
    }
}
static void band_view(const char *name, int moment)
{
    struct mix m = scene(moment); struct cv v = { out, 0, 0, CDJV_W, CDJV_H, 0 }; struct lane_view lv; struct lane_geom g; const int Y = 164, H = 130, X = 10; int x;
    for (int d = 0; d < 2; d++) { s.deck[d].plan[0] = 0; s.deck[d].level = (uint16_t)(256 * m.now[d][3] / 1000); }          /* ON AIR and the red strip: what is heard */
    stacked(); cv_rect(&v, 0, 44, CDJV_W, 368, T_BG);
    for (int d = 0; d < 2; d++) {                                         /* the number goes on down to the band */
        uint16_t ink, t = xrr_deck_tile(d, s.deck[d].playing ? TILE_PLAYS : TILE_OTHER, &ink); int y = d ? 296 : 0, h = d ? 160 : 162; char n[2] = { (char)('1' + d), 0 };
        cv_rect(&v, 0, y, 41, h, t); if (!d) cv_chosen(&v, 0, y, 41, h); cv_text_mid(&v, 0, y, 41, h, n, T_KEY, ink); cv_rect(&v, 42, y, 5, h, T_PANEL); int l = h * m.now[d][3] / 1000; cv_rect(&v, 42, y + h - l, 5, l, T_AIR);
        const struct cdjv_rect r = R(52, d ? 296 : 78, 744, 84), all = R(52, d ? 381 : 47, 744, 30); whole(&v, d, all);
        lane_geometry(&g, &r, s.playhead_q8, 2); g.meet = d ? -1 : 1; g.thin = 2; lane(&v, d, &g, &lv, ring_a); g.thin = 0; marks(&v, d, &g, &all, moment); cv_rect(&v, g.x + g.head, r.y, 2, r.h, T_HEAD);
    }
    cv_rect(&v, 0, Y, CDJV_W, H, T_PANEL); cv_rect(&v, 0, Y, CDJV_W, 1, F_LINE); cv_rect(&v, 0, Y + H - 1, CDJV_W, 1, F_LINE);
    x = who(&v, X, Y + 6, 36, moment != YOURS, T_PANEL) + 12; cv_text(&v, x, Y + 9, moment == YOURS ? "YOU MIX NOW" : HEAD[moment], T_KEY, moment == MIXING ? T_OK : T_TEXT);
    if (moment != YOURS) {
        x = cv_text(&v, X, Y + 55, moment == MIXING ? "COMES IN" : "NEXT", T_S, T_DIM) + 10;
        cv_rect(&v, x, Y + 50, 20, 24, F_REST); cv_frame(&v, x, Y + 50, 20, 24, F_FRAME); cv_text_mid(&v, x, Y + 50, 20, 24, "2", T_S, T_TEXT);
        x = UI(x + 28, Y + 51, &UI_L, "Glass Signal", T_TEXT, T_PANEL) + 14; cv_text(&v, x, Y + 46, "same genre, key fits", T_S, T_DIM); cv_text(&v, x, Y + 65, "8A to 9A   128.0", T_S, T_DIM);
        if (moment == FAR_OFF) { chips(X, Y + 86); cv_text(&v, X, Y + 111, "TURN: choose   PUSH: do it", T_S, T_DIM); }
        else plan_line(&v, X + 18, Y + 86, 500, moment <= BEFORE ? IN_AT - 16 : IN_AT - 4, IN_AT + OUT + 16);
    } else {
        UI(X, Y + 54, &UI_M, "Both songs are yours. Nothing moves by itself.", T_TEXT, T_PANEL); UI(X, Y + 80, &UI_R, "Radio goes on when one song plays alone. PUSH: now", T_DIM, T_PANEL); UI(X, Y + 104, &UI_R, "HOLD SHIFT + SYNC: Radio off", T_DIM, T_PANEL);
    }
    mixers(&v, 594, Y + 44, 40, 52, 72, &m);
    cv_rect(&v, 386, 459, 414, 21, T_PANEL); right(&v, 792, 462, moment == YOURS ? "PUSH: Radio goes on" : "SHIFT + SYNC: next view", T_S, T_DIM);
    lk_save(g_dir, name, out);
}

/* ------------------------------ B: what one will hear, on one line of time ------------------------------ */
static double curve(int d, double beat, int bass)                         /* what is heard of song d at that beat of song 1, 0 .. 1; the mix as SMOOTH does it, in short */
{
    double x = (beat - IN_AT) / OUT; if (bass) return d ? beat >= IN_AT + SWAP : beat < IN_AT + SWAP;
    double up = x * 2.2, down = (1 - x) * 2.2; up = d ? up : down; return up < 0 ? 0 : up > 1 ? 1 : up;
}
static void run_lane(struct cv *v, int d, int y, int h, int moment)
{
    struct lane_geom g = { .x = 0, .y = y, .w = CDJV_WIDE_W, .h = h, .ext = (h - LANE_RAIL - 9) / 2, .gut = 5, .thin = 2, .head = 100 }; struct lane_view lv; uint16_t col[3], blue; const struct cdjv_deck keep = s.deck[d]; double beat_px = s.bar_px / 4.0;
    g.w = 552; if (d && moment <= BEFORE) { s.deck[1].pos_smp = lk_smp(&lk[1], IN2 - (IN_AT - now1)); s.deck[1].playing = 1; }          /* it stands where it will be heard */
    s.deck[d].plan[0] = 0; s.deck[d].ncues = 0; lane(v, d, &g, &lv, ring_a); wave_colors(&s.deck[d], col); s.deck[d] = keep; blue = 0;
    int mid = y + LANE_RAIL + g.gut + g.ext - 1; (void)blue;
    for (int i = 0; i < g.w; i++) {
        double b = now1 + (i - g.head) / beat_px, vol = moment == YOURS ? 1 : curve(d, b, 0); int bass = moment == YOURS || curve(d, b, 1) > 0, top = (int)(g.ext * vol), before = d && b < IN_AT;
        if (i >= g.head - 2 && i < g.head + 4) continue;
        for (int r = 0; r < g.ext; r++) for (int k = 0; k < 2; k++) {
            uint16_t *p = v->px + (k ? mid + r : mid - r) * CDJV_W + g.x + i, a = *p; if (before) { *p = T_LANE; continue; }
            int b5 = a & 31, r5 = a >> 11, is_low = b5 > 14 && r5 < 12;       /* the bass: the painter's blue */
            if (a != T_LANE && (r >= top || (is_low && !bass))) *p = cv_mix(T_LANE, a, 70);
            if (moment != YOURS && r == top && top < g.ext && top > 0) *p = T_TEXT;
        }
        if (before) for (int q = y; q < y + h; q++) if (q < mid - g.ext || q > mid + g.ext) v->px[q * CDJV_W + g.x + i] = T_BG;
    }
}
static void run_view(const char *name, int moment)
{
    struct mix m = scene(moment); struct cv v = { out, 0, 0, CDJV_W, CDJV_H, 0 }; const int L0 = 116, LH = 104; char t[24]; int x;
    stacked(); cv_rect(&v, 0, 0, CDJV_W, 456, T_BG); lk_zoom(&s, 552, 28, 12800);
    /* who, what and how to take over: one row over all of it */
    cv_rect(&v, 0, 0, CDJV_W, 50, T_PANEL); x = who(&v, 8, 5, 40, moment != YOURS, T_PANEL) + 16; cv_text(&v, x, 13, moment == YOURS ? "YOU MIX NOW" : HEAD[moment], T_KEY, moment == MIXING ? T_OK : T_TEXT);
    if (moment == YOURS) { right(&v, 792, 9, "Radio goes on when", T_S, T_DIM); right(&v, 792, 27, "one song plays alone", T_S, T_DIM); }
    for (int d = 0; d < 2; d++) {
        const struct cdjv_deck *k = &s.deck[d]; int y = d ? 332 : 56; uint16_t ink, tile = xrr_deck_tile(d, k->playing ? TILE_PLAYS : TILE_OTHER, &ink); uint32_t left = k->total_ms - k->elapsed_ms; char n[2] = { (char)('1' + d), 0 };
        cv_rect(&v, 8, y, 44, 52, tile); if (!d) cv_chosen(&v, 8, y, 44, 52); cv_text_mid(&v, 8, y, 44, 52, n, T_KEY, ink);
        const char *state = d ? moment <= BEFORE ? "NEXT" : moment == MIXING ? "COMING IN" : "PLAYS" : moment == MIXING ? "GOING OUT" : "PLAYS NOW"; char a[64]; cv_text(&v, 64, y + 2, state, T_S, d && moment <= BEFORE ? T_TEXT : T_OK);
        cv_text(&v, 64 + cv_text_w(state, T_S) + 14, y + 2, d && moment != YOURS ? "same genre, key fits: 8A to 9A" : k->artist, T_S, T_DIM); (void)a; ui_text_fit(&(ui_surface){ out, CDJV_W, CDJV_H }, 64, y + 24, 440, &UI_L, k->title, T_TEXT, T_BG);
        snprintf(t, sizeof t, "%02u:%02u", left / 60000, left / 1000 % 60); right(&v, 656, y + 10, t, T_BIG, T_TEXT); face_play(&v, 518, y + 19, k->playing ? 2 : 1);
        cv_frame(&v, 672, y, 120, 52, k->master ? T_MASTER : F_FRAME); if (k->master) cv_chip(&v, 672, y, 16, "MASTER", T_MASTER, 1); else if (k->sync) cv_chip(&v, 672, y, 16, "SYNC", T_TEXT, 1); right(&v, 785, y + 21, "128.0", T_KEY, k->master ? T_MASTER : T_TEXT);
        run_lane(&v, d, L0 + d * (LH + 2), LH, moment);
    }
    if (moment != YOURS) {                                                /* the marks go through both songs */
        double px = s.bar_px / 4.0; const struct { int beat; const char *t; } M[] = { { IN_AT, "MIX" }, { IN_AT + SWAP, "BASS" }, { IN_AT + OUT, "OUT" } };
        for (int i = 0; i < 3; i++) {
            int mx = 100 + (int)((M[i].beat - now1) * px + .5); if (mx < 108 || mx > 540) continue;
            cv_rect(&v, mx - 1, L0, 4, 2 * LH + 2, T_BG); for (int q = L0; q < L0 + 2 * LH + 2; q += 9) cv_rect(&v, mx, q, 2, 6, T_TEXT);
            int fw = cv_text_w(M[i].t, T_S) + 12; snprintf(t, sizeof t, i < 2 ? "%d BARS" : "%d", (int)ceil((M[i].beat - now1) / 4)); int all = fw + cv_text_w(t, T_S) + 14, fx = mx + all > 592 ? mx - all + 2 : mx;
            cv_rect(&v, fx - 1, L0 - 1, all + 2, 24, T_BG); cv_frame(&v, fx, L0, fw, 22, T_TEXT); cv_text_mid(&v, fx, L0, fw, 22, M[i].t, T_S, T_TEXT); cv_text(&v, fx + fw + 6, L0 + 4, t, T_S, T_TEXT);
        }
    }
    mixers(&v, 572, L0 + 26, 138, 57, -24, &m);
    if (moment == FAR_OFF) { cv_rect(&v, 58, 390, 700, 24, T_BG); chips(64, 392); cv_text_mid(&v, 104, L0 + LH + 2 + LANE_RAIL, 448, LH - LANE_RAIL, "READY, NOT HEARD YET", T_S, T_DIM); }
    if (moment == BEFORE) cv_text(&v, 64, 396, "Deck 2 comes up without its bass. Then the bass goes over, then deck 1 goes out.", T_S, T_DIM);
    if (moment == MIXING) cv_text(&v, 64, 396, "Deck 2 comes up without its bass. Then the bass goes over, then deck 1 goes out.", T_S, T_DIM);
    if (moment == YOURS) cv_text(&v, 64, 396, "Both songs are yours. Nothing moves by itself.", T_S, T_DIM);
    cv_text(&v, 64, 422, moment == YOURS ? "PUSH: Radio goes on now     HOLD SHIFT + SYNC: Radio off" : moment == FAR_OFF ? "TURN: choose     PUSH: do it     SHIFT + SYNC: next view" : "SHIFT + SYNC: next view     HOLD: Radio off", T_S, T_DIM);
    lk_save(g_dir, name, out);
}

/* ------------------------------ MINIMISED and FLOATING, by their own code ------------------------------ */
static void sizes(struct am_win *w, const struct mix *m) { for (int d = 0; d < 2; d++) { for (int i = 0; i < 4; i++) { w->pic[d].knob[i] = (uint8_t)(m->knob[d][i] * 255 / 1000); w->pic[d].now[i] = (uint8_t)(m->now[d][i] * 255 / 1000); } w->pic[d].up = m->up[d]; w->pic[d].down = m->down[d]; } }
static void small_ones(void)
{
    struct mix m = scene(BEFORE); radio_card k; struct am_win w; memset(&k, 0, sizeof k); memset(&w, 0, sizeof w);
    for (int d = 0; d < 2; d++) s.deck[d].level = (uint16_t)(256 * m.now[d][3] / 1000);          /* ON AIR: what is heard */
    stacked(); k.on = 1; strcpy(k.sign, "RADIO"); strcpy(k.main, "Glass Signal"); strcpy(k.right, "IN 4 BARS"); looks_line(&k, out); lk_save(g_dir, "minimised", out);
    w.colour = AMW_GREEN; w.from = 1; w.green = 1; strcpy(w.head, "MIXES IN 16 BEATS"); strcpy(w.sign, "RADIO"); strcpy(w.main, "Glass Signal"); strcpy(w.does, "First without its bass"); strcpy(w.foot, "Fader, LOW: yours"); strcpy(w.out, "HOLD SHIFT + SYNC: off");
    w.green = 0; w.decks = 1; sizes(&w, &m);
    const struct { const char *n; int x, y, w; } P[] = { { "floating-right", 428, 180, 368 }, { "floating-center", 320, 180, 272 }, { "floating-left", 52, 180, 232 } };
    for (int i = 0; i < 3; i++) { struct am_win q = w; if (P[i].w < 300) q.out[0] = 0; stacked(); looks_line(&(radio_card){ 0 }, out); memcpy(out, c.px, sizeof out); looks_window(&q, P[i].w, out, P[i].x, P[i].y); lk_save(g_dir, P[i].n, out); }
}
int main(int argc, char **a)
{
    if (argc < 2) return 1;
    g_dir = a[1];
    static const char *const N[] = { "1-most-of-the-time", "2-four-bars-before", "3-in-the-mix", "4-you-mix" }; char f[64];
    for (int i = 0; i < MOMENTS; i++) { snprintf(f, sizeof f, "A-player-%s", N[i]); band_view(f, i); snprintf(f, sizeof f, "B-player-%s", N[i]); uint32_t a_px = lanes_px; lanes_px = 0; run_view(f, i); printf("waveforms, pixels a picture: A %u, B %u\n", a_px, lanes_px); lanes_px = 0; }
    small_ones();
    return 0;
}
