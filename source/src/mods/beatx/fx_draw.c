/* fx_draw.c -- ExtendRR: the FX page drawn, and the small signs of it outside the page.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The page takes the lower part of the screen: both waveforms and the player's own Beat FX column stay in sight.
 * Green is what sounds, and nothing else: with one effect on, one tile. An amber line under a tile is what is set and does not sound
 * now: the effect FX ON/OFF would switch on, the way out. White is the cursor, amber the value BEAT has.
 * With one or two rows more (fx_chain.h, fx_more) they stand closer. For a chain the page says in words what LEVEL and BEAT move.
 * A Color FX that is on beside the Beat FX is named with it, and which key ends both.
 */
#include "../../core/xrr.h"
#include "fx_draw.h"

#define W  796                                       /* not 800: that wide it would take the plane for itself (platform/display.h) */
#define H  190                                       /* below the waveforms, which end at 285 */
#define TILE_X 108
#define WIDE   111
#define STEP_X 114
#define BAR_H  50
#define RIGHT  300                                   /* CHANNEL and BEAT */
#define BEAT_X (RIGHT + 50)
#define PANEL_W 102
#define PANEL_H 194
#define LOW_H  22
static const struct place { int8_t h, step, top, bar; } PLACE[3] = { { 28, 33, 7, 113 }, { 23, 26, 6, 113 }, { 20, 22, 4, 118 } };      /* a tile and its step down, the first one, the controls; by how many rows there are more */

const float FX_LENGTH[FX_LENGTHS] = { .0625f, .125f, .25f, .5f, .75f, 1.f, 2.f, 4.f, 8.f, 16.f };
static const char *const LENGTH[FX_LENGTHS] = { "1/16", "1/8", "1/4", "1/2", "3/4", "1", "2", "4", "8", "16" };
static const struct { const char *name; int8_t ch; } CHANNEL[5] = { { "MIC", FXC_MIC }, { "AUX", FXC_AUX }, { "DECK 1", FXC_DECK1 }, { "DECK 2", FXC_DECK2 }, { "MASTER", FXC_MASTER } };
static uint16_t channel_ink(int ch) { return ch == FXC_DECK1 ? UI_DECK1 : ch == FXC_DECK2 ? UI_DECK2 : UI_WHITE; }

static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static struct fx_show g_show;
static uint16_t g_px[W * H], g_small[W * LOW_H], g_panel[PANEL_W * PANEL_H];

static void chip(const ui_surface *s, int x, int y, int w, int h, const char *t, int lit, uint16_t c, int cursor)
{
    uint16_t bg = lit ? c : FXD_REST;
    ui_block(s, x, y, w, h, cursor ? UI_WHITE : bg, UI_BLACK);
    if (cursor) ui_block(s, x + 2, y + 2, w - 4, h - 4, bg, UI_WHITE);
    ui_text(s, x + (w - ui_text_w(&UI_S, t)) / 2, y + (h - UI_S.cap) / 2, &UI_S, t, lit ? UI_BLACK : UI_WHITE, bg);
}
void fxd_mark(const ui_surface *s, int x, int y, uint16_t c) { ui_fill(s, x, y, FXD_MARK, FXD_MARK, c); }
enum { TI_STOCK = 1, TI_PLUS = 2, TI_SEVEN = 4 };                  /* signs on a tile: the player's own; it goes with what is on; its row has seven */
static void tile(const ui_surface *s, const struct place *p, const ui_font *f, int col, int row, const char *t, int can, int taken, int runs, int cursor, int signs)
{
    int step = signs & TI_SEVEN ? STEP_X - 20 : STEP_X, TILE_W = signs & TI_SEVEN && col == 6 ? WIDE + 6 : step - (STEP_X - WIDE), x = TILE_X + col * step, y = p->top + row * p->step, TILE_H = p->h;
    uint16_t bg = runs ? UI_GREEN : cursor ? FXD_SLATE : FXD_REST;
    if (cursor) { ui_block(s, x, y, TILE_W, TILE_H, UI_WHITE, UI_BLACK); ui_block(s, x + 2, y + 2, TILE_W - 4, TILE_H - 4, bg, UI_WHITE); }
    else ui_block(s, x, y, TILE_W, TILE_H, bg, UI_BLACK);
    if (ui_text_w(f, t) > TILE_W - (signs & TI_PLUS ? 34 : 6)) f = &UI_S;      /* room for it */
    int tw = ui_text_w(f, t), left = signs & TI_PLUS && tw > TILE_W - 34 ? 12 : 0;      /* a long name moves aside for the + */
    ui_text(s, x + (TILE_W - left - tw) / 2, y + (TILE_H - f->cap) / 2, f, t, runs ? UI_BLACK : can ? UI_WHITE : UI_DIM, bg);
    if (taken && !runs) ui_fill(s, x + 8, y + TILE_H - (cursor ? 4 : 3), TILE_W - 16, 2, UI_WHITE);
    if (signs & TI_STOCK) fxd_mark(s, x + 5, y + 5, runs ? UI_BLACK : FXD_FRAME);
    if (signs & TI_PLUS) ui_text(s, x + TILE_W - 13, y + (TILE_H - UI_S.cap) / 2, &UI_S, "+", UI_WHITE, bg);
}
/* LEVEL as the knob stands: three quarters of a ring, open at the bottom. Every pixel is looked at in 4 x 4 places */
static float round_of(float u, float v)              /* the way round, clockwise from where the ring begins: 1 = a quarter */
{
    float a = cfx_absf(u) + cfx_absf(v);
    return v >= 0.f ? (u >= 0.f ? v / a : 1.f - u / a) : (u < 0.f ? 2.f - v / a : 3.f + u / a);
}
static uint16_t shade(uint16_t c, int n) { return (uint16_t)((c >> 11) * n / 16 << 11 | (c >> 5 & 63) * n / 16 << 5 | (c & 31) * n / 16); }      /* n / 16 of it on black */
void fxd_dial(const ui_surface *s, int cx, int cy, int percent, uint16_t c) { fxd_knob(s, cx, cy, 22, &UI_B, percent, c); }
static float way_round(int percent)                /* as round_of counts it */
{
    float sn, cs, end = 0.03f * (float)percent; int q = end < 3.f ? (int)end : 2;
    cfx_sincos(0.5f * CFX_PI * (end - (float)q), &sn, &cs);
    return (float)q + sn / (sn + cs);
}
void fxd_ring(const ui_surface *s, int cx, int cy, int r, int from, int to, uint16_t c)      /* r: how large, a fifth of it is the ring */
{
    const float in = (float)(r - r / 4), near = in * in, far = (float)(r * r), start = way_round(from), end = way_round(to);
    for (int j = -r; j < r; j++) for (int i = -r; i < r; i++) {
        int on = 0, all = 0;
        for (int k = 0; k < 16; k++) {
            float x = (float)i + 0.125f + 0.25f * (float)(k & 3), y = (float)j + 0.125f + 0.25f * (float)(k >> 2), d = x * x + y * y, a;
            if (d > far || d < near || (a = round_of(y - x, -x - y)) >= 3.f) continue;
            all++; on += to > from && a >= start && a <= end;
        }
        if (all) ui_fill(s, cx + i, cy + j, 1, 1, on * 2 > all ? shade(c, all) : shade(UI_DIM, all / 2));
    }
}
void fxd_knob(const ui_surface *s, int cx, int cy, int r, const ui_font *f, int percent, uint16_t c)
{
    char t[8]; fxd_ring(s, cx, cy, r, 0, percent, c);
    snprintf(t, sizeof t, "%d", percent);
    ui_text(s, cx - ui_text_w(f, t) / 2, cy - f->cap / 2, f, t, UI_WHITE, UI_BLACK);
}
/* a bar of TRANS GATE as it chops now: high = open */
void fxd_steps(const ui_surface *s, int x, int y, int w, int h, const struct fx_show *v, int pick, uint16_t c)
{
    float level = (v->tile >= FXT_N ? 0.005f : 0.01f) * (float)v->level;            /* fx_part_level */
    for (int i = 0; i < w; i++) {
        int open = (int)(fx_gate_open(pick, v->speed, 4.f * (float)i / (float)w, level, (float)v->bpm_x10 / 10.f) * (float)h + .5f);
        ui_fill(s, x + i, y + h - open, 1, open, c);
        ui_fill(s, x + i, y, 1, h - open, i * 4 % w < 4 ? UI_DIM : UI_LINE);
    }
}
static struct fx_parts parts_of(const struct fx_show *v) { return fx_parts(v->tile, v->own); }
int fxd_tile_at(const struct fx_show *v, int i)
{
    struct fx_parts p = parts_of(v);
    return i && p.tile[1] >= 0 && v->stand ? v->stand - 1 : p.tile[i];
}
int fxd_part(const struct fx_show *v, int c)
{
    struct fx_parts p = parts_of(v);
    for (int i = 0; i < 2; i++) if (v->part[i] && c >= 0 && (c == p.tile[i] || c == fxd_tile_at(v, i))) return v->part[i] - 1;
    return 100;
}
const char *fxd_name(const struct fx_show *v, char *n, size_t cap)
{
    if (!fxd_chain(v)) return v->tile >= 0 ? FX_TILE[v->tile].name : "NOTHING";
    fx_chain_name(n, cap, fxd_tile_at(v, 0), fxd_tile_at(v, 1));
    return n;
}
int fxd_set(const struct fx_show *v, int i)
{
    struct fx_parts p = parts_of(v);
    return i == v->tile || (i < FXT_N && (i == p.tile[0] || i == p.tile[1] || (i >= 0 && i == fxd_tile_at(v, 1))));
}
int fxd_lit(const struct fx_show *v, int i) { return v->on && fxd_set(v, i); }
int fxd_count(const struct fx_show *v) { return (v->on ? 1 + (parts_of(v).tile[1] >= 0) : 0) + (v->color[0] != 0); }
void fxd_names(const struct fx_show *v, char *o, size_t cap)
{
    struct fx_parts p = parts_of(v); const char *a = !v->on ? "" : p.tile[0] >= 0 ? FX_TILE[(int)p.tile[0]].name : "BEAT FX", *b = v->on && p.tile[1] >= 0 ? FX_TILE[fxd_tile_at(v, 1)].name : "";
    snprintf(o, cap, "%s%s%s%s%s%s", a, b[0] ? " + " : "", b, a[0] && v->color[0] ? " + " : "", v->color[0] ? "COLOR " : "", v->color);
}
struct fx_join fxd_join(const struct fx_show *v, int i)
{
    struct fx_parts p = parts_of(v);
    if (v->gone.is) return fx_join(v->gone.a, v->gone.b, i, v->pair ? 2 : 0);      /* that comes back for it */
    return fx_join(v->on ? p.tile[0] : -1, v->on ? p.tile[1] : -1, i, v->pair ? 2 : 0);
}
/* the effect of ours BEAT is for; in a chain only where BEAT is a choice */
const struct fx_def *fxd_def(const struct fx_show *v)
{
    struct fx_parts p = parts_of(v);
    return p.beat >= 0 ? &FX_LIST[(int)p.f[(int)p.beat]] : NULL;
}
/* which pattern TRANS GATE has, alone or in a chain; -1 = it is not on */
int fxd_gate(const struct fx_show *v)
{
    struct fx_parts p = parts_of(v);
    for (int i = 0; i < 2; i++) if (p.f[i] == FXL_TRANS_GATE) return i == p.beat ? v->beat : v->stays >= 0 ? v->stays : 0;
    return -1;
}
/* a chain's BEAT: for which of the two it is (2 = both); and what the other one keeps, "" = nothing to keep */
int fxd_beat_for(const struct fx_show *v, char *keeps, size_t cap)
{
    struct fx_parts p = parts_of(v); int two = p.f[1] >= 0, uses[2], own;
    const struct fx_def *d[2] = { two ? &FX_LIST[(int)p.f[0]] : NULL, &FX_LIST[(int)p.f[two]] };
    for (int i = 0; i < 2; i++) uses[i] = !d[i] || !d[i]->picks;         /* BEAT as a length */
    own = p.beat >= 0 ? p.beat : uses[0] && uses[1] ? 2 : uses[1];
    if (cap) keeps[0] = 0;
    if (cap && own < 2) {
        int o = !own; const char *what = d[o] && d[o]->picks > 1 && v->stays >= 0 ? d[o]->pick[v->stays] : uses[o] ? v->value : "";
        if (what[0]) snprintf(keeps, cap, "%s stays %s", FX_SHORT[fxd_tile_at(v, o)], what);
    }
    return own;
}
static void speed_says(const struct fx_show *v, char *o, size_t n) { snprintf(o, n, "TURN: speed %s", fx_speed_name(v->speed, (float)v->bpm_x10 / 10.f)); }

/* what BEAT stands at: a choice by its name, a length as the player says it, or NULL = this effect does not use it */
const char *fxd_beat(const struct fx_show *v)
{
    const struct fx_def *f = fxd_def(v);
    if (f == &FX_LIST[FXL_RISER] && !v->beat) return "NO TREMOLO";       /* "NOISE RISER OFF" would say something else */
    return f && v->picks > 1 ? f->pick[v->beat] : f && v->picks ? NULL : v->value;
}
/* what the effect on the controls does with BEAT, in words or as a picture: left, under its name */
static void left_line(const ui_surface *s, int x, int y, int w, const struct fx_show *v)
{
    const struct fx_def *f = fxd_def(v); char t[48];
    if (v->why >= FXS_NO_TYPES) { ui_text_fit(s, x, y, w, &UI_S, v->why == FXS_STOCK ? "Beat FX now is at STOCK" : "Beat FX types are off", UI_WHITE, UI_BLACK); return; }
    if (v->color[0] && !fxd_chain(v)) {              /* more important than what its BEAT does; beside two the name says it */
        snprintf(t, sizeof t, "%s: the COLOR knobs", v->color);
        ui_text_fit(s, x, y, w, &UI_S, t, UI_WHITE, UI_BLACK);
        return;
    }
    if (v->waits) { ui_text_fit(s, x, y, w, &UI_S, FXD_WAITS, UI_WHITE, UI_BLACK); return; }
    if (fxd_chain(v)) {
        struct fx_parts p = parts_of(v); int who = fxd_beat_for(v, NULL, 0);
        snprintf(t, sizeof t, "LEVEL: both, BEAT: %s", who > 1 ? "both" : FX_SHORT[fxd_tile_at(v, who)]);
        ui_text_fit(s, x, y, w, &UI_S, t, UI_WHITE, UI_BLACK);
        if (p.f[0] == FXL_NOISE_UP || p.f[1] == FXL_NOISE_UP) { ui_fill(s, x, y + 15, w, 2, UI_LINE); ui_fill(s, x, y + 15, w * (v->on ? v->far : 0) / 100, 2, UI_WHITE); }
        return;
    }
    if (f == &FX_LIST[FXL_TRANS_GATE]) { fxd_steps(s, x, y - 2, w, 14, v, v->beat, v->on ? UI_WHITE : UI_GREY); return; }
    if (f == &FX_LIST[FXL_NOISE_UP]) {
        ui_fill(s, x, y + 3, w, 5, UI_LINE); ui_fill(s, x, y + 3, w * (v->on ? v->far : 0) / 100, 5, UI_WHITE);
        return;
    }
    if (v->tile >= 0) ui_text_fit(s, x, y, w, &UI_S, f || v->tile == FXT_REV_ROLL ? "On the stock screen: TRANS" : "Stock effect", UI_GREY, UI_BLACK);
}
static void controls(const ui_surface *s, const struct fx_show *v, int BAR_Y)
{
    const struct fx_def *f = fxd_def(v); int y1 = BAR_Y + 3, y2 = BAR_Y + 27, x = RIGHT; char t[40];
    ui_fill(s, 8, BAR_Y - 4, W - 16, 1, UI_LINE);
    fxd_dial(s, 32, BAR_Y + BAR_H / 2 + 1, v->level, UI_WHITE);
    const char *n = fxd_name(v, t, sizeof t); size_t len = fxd_chain(v) ? strlen(t) : 0;
    if (len && v->color[0]) snprintf(t + len, sizeof t - len, "+%s", v->color);
    int wide = ui_text_w(&UI_M, n) > 150;
    ui_text_fit(s, 62, y1 + (wide ? 5 : 2), 150, wide ? &UI_S : &UI_M, n, UI_WHITE, UI_BLACK);
    char many[8]; int count = fxd_count(v); snprintf(many, sizeof many, "%d ON", count);
    chip(s, 218, y1, 66, 20, count > 1 ? many : v->on ? "FX ON" : "FX OFF", v->on, FXD_LIGHT, 0);
    left_line(s, 62, y2 + 5, 222, v);
    for (int i = 0; i < 5; i++) chip(s, x + i * 98, y1, 94, 20, CHANNEL[i].name, CHANNEL[i].ch == v->ch, channel_ink(CHANNEL[i].ch), 0);
    if (v->rows) {                                   /* patterns: the knob goes through them, and BEAT < > where it is not the player's effect's */
        int from = 0; const char *const *pick = FX_LIST[(int)v->row].pick;
        if (f != &FX_LIST[(int)v->row]) { ui_text(s, x, y2 + 5, &UI_S, "BEAT", UI_GREY, UI_BLACK); ui_text_fit(s, BEAT_X, y2 + 5, 76, &UI_S, v->value, UI_WHITE, UI_BLACK); from = 130; }
        int wide = 0, w; for (int i = 0; i < v->rows; i++) wide += ui_text_w(&UI_S, pick[i]) + 4;
        for (int i = 0, room = (486 - from + 4 - wide) / v->rows; i < v->rows; i++, from += w + 4) { w = ui_text_w(&UI_S, pick[i]) + room; chip(s, x + from, y2, w, 20, pick[i], i == v->row_at, FXD_LIGHT, v->cur == FXT_SET + i); }
        return;
    }
    ui_text(s, x, y2 + 5, &UI_S, "BEAT", UI_GREY, UI_BLACK);
    if (f && v->picks == 1) ui_text(s, BEAT_X, y2 + 5, &UI_S, "has no effect here", UI_GREY, UI_BLACK);
    else if (f || v->tile == FXT_REV_ROLL || (fxd_chain(v) && !parts_of(v).stock)) for (int i = 0; i < FX_LENGTHS; i++) chip(s, BEAT_X + i * 44, y2, 40, 20, LENGTH[i], i == v->beat, FXD_LIGHT, 0);
    else ui_text(s, BEAT_X, y2 + 5, &UI_S, v->value[0] ? v->value : "see the stock screen", v->value[0] ? UI_WHITE : UI_GREY, UI_BLACK);
}
/* what a push on an effect that is not on does */
const char *fxd_push(const struct fx_show *v, int i, char *o, size_t cap)
{
    struct fx_join j = i < FXT_N ? fxd_join(v, i) : (struct fx_join){ .gone = -1 };
    if (i >= FXT_N) return v->on ? "play these two" : "switch both on";
    if (!v->on) return "switch it on";
    if (v->one) return "only this effect";
    if (j.gone < 0) return "add it";
    snprintf(o, cap, "in place of %s", FX_TILE[v->stand && j.gone == fx_parts(v->tile, v->own).tile[1] ? v->stand - 1 : j.gone].name); return o;
}
static void hints(const ui_surface *s, const struct fx_show *v)
{
    static const char *const SAYS[] = { NULL, "Not enough memory for the " XRR_PRODUCT " effects. The stock effects work.",
        "The " XRR_PRODUCT " effects are switched off (beatx = off). The stock effects work.", "Beat FX types are switched off (rrfx = off): nothing can be chosen here.",
        "Beat FX is set to STOCK. To choose here: MENU > Beat FX, any effect." };
    int x = 10, y = H - 6 - UI_S.cap, set = v->cur >= FXT_SET, way = !set && v->cur >= FXT_WAY, own = v->cur == FXT_N + FX_OWN, is = fxd_lit(v, v->cur);
    char t[64], to[32]; const char *push = set ? (v->cur - FXT_SET == v->row_at ? "already set" : "set it") : way ? (v->cur - FXT_WAY == v->way ? "already set" : "end the effect this way")
        : is ? "switch it off" : fxd_push(v, v->cur, to, sizeof to);
    if (v->why) { ui_text(s, x, y, &UI_S, SAYS[v->why], UI_WHITE, UI_BLACK); ui_text_right(s, W - 10, y, &UI_S, "BACK: back", UI_GREY, UI_BLACK); return; }
    if (v->said[0]) { ui_fill(s, 0, y - 5, W, H - y + 5, FXD_SLATE); ui_text_fit(s, x, y, W - 20, &UI_S, v->said, UI_WHITE, FXD_SLATE); return; }
    if (v->manual && v->hand) { snprintf(t, sizeof t, "TURN: how fast, now %s", fx_speed_name(v->speed, (float)v->bpm_x10 / 10.f)); ui_text(s, x, y, &UI_S, t, UI_WHITE, UI_BLACK); ui_text_right(s, W - 10, y, &UI_S, "PUSH: choose effects again", UI_GREY, UI_BLACK); return; }
    if (v->step) {                                   /* OWN is put together */
        if (v->step == 1) snprintf(t, sizeof t, "OWN, 1 of 2: which effect is first?"); else snprintf(t, sizeof t, "OWN, 2 of 2: which effect follows %s?", FX_SHORT[v->first]);
        x = ui_text(s, x, y, &UI_S, t, UI_WHITE, UI_BLACK) + 2 * UI_GAP;
        x = ui_hint(s, x, y, UI_I_PUSH, NULL, v->step == 1 ? "set as first" : "set and play", UI_WHITE) + 2 * UI_GAP;
        ui_hint(s, x, y, UI_I_N, "BACK", "back", UI_GREY);
        return;
    }
    if (v->chains < 0 && v->cur >= FXT_N && !way && !set) { ui_text(s, x, y, &UI_S, "Not enough memory for two effects. One at a time works.", UI_WHITE, UI_BLACK); return; }
    if (own && v->own < 0) push = "choose two effects";
    x = ui_hint(s, x, y, UI_I_TURN, NULL, "choose", UI_GREY) + 2 * UI_GAP;
    x = ui_hint(s, x, y, UI_I_PUSH, NULL, push, UI_WHITE) + 2 * UI_GAP;
    if (own && v->own >= 0) x = ui_hint(s, x, y, UI_I_N, "SHIFT + PUSH", "choose two again", UI_GREY) + 2 * UI_GAP;
    else if (is && v->picks > 1) x = ui_hint(s, x, y, UI_I_N, "BEAT < >", "pattern", UI_GREY) + 2 * UI_GAP;
    else x = ui_hint(s, x, y, UI_I_N, "SHIFT + TURN", "rows", UI_GREY) + 2 * UI_GAP;
    x = v->track[0] ? ui_text(s, x, y, &UI_S, v->track, UI_GREY, UI_BLACK) : ui_hint(s, x, y, UI_I_N, "BACK", "back", UI_GREY);
    t[0] = 0;
    if (fxd_chain(v)) fxd_beat_for(v, t, sizeof t);          /* "GATE stays STEADY" */
    else if (v->manual) snprintf(t, sizeof t, "PUSH on MANUAL, TURN: how fast");
    if (t[0]) ui_text_right(s, W - 10, y, &UI_S, t, v->manual ? UI_WHITE : UI_GREY, UI_BLACK);
    else {
        const char *is = v->on ? "stock   + can be added" : "stock effect"; int e = W - 10 - ui_text_w(&UI_S, is);
        if (e - 24 > x) { ui_text(s, e, y, &UI_S, is, UI_GREY, UI_BLACK); fxd_mark(s, e - 10, y + 3, FXD_FRAME); }
    }      /* what the signs say */
}
/* Any thread that owns px, W x H: demo mode draws it too */
void fx_draw_page(const struct fx_show *v, uint16_t *px)
{
    const ui_surface s = { px, W, H }; const struct place *p = &PLACE[(v->chains != 0) + (v->more != 0)]; int rows = v->more ? FXT_ROWS : FXT_ROWS - 1, row = rows;
    #define ROW_TEXT(r) (p->top + (r) * p->step + (p->h - UI_S.cap) / 2)
    ui_fill(&s, 0, 0, W, H, UI_BLACK); ui_fill(&s, 0, 0, W, 1, UI_CYAN);
    for (int r = 0; r < rows; r++) {
        ui_text(&s, 8, ROW_TEXT(r), &UI_S, FX_TILE_ROW[r], UI_GREY, UI_BLACK);
        for (int c = 0, more = r == FXT_ROWS - 1; c < (more ? FXT_N - FXT_MORE : FXT_COLS); c++) {
            int i = r * FXT_COLS + c, can = !v->why || (v->why < FXS_NO_TYPES && FX_TILE[i].stock);
            if (v->step) can = v->step == 1 || fx_chain_can(v->first, i);
            tile(&s, p, &UI_B, c, r, FX_TILE[i].name, can, v->step ? v->step == 2 && i == v->first : fxd_set(v, i), !v->step && fxd_lit(v, i), i == v->cur,
                (more ? TI_SEVEN : 0) | (FX_TILE[i].stock ? TI_STOCK : 0) | (!v->step && v->on && can && !fxd_lit(v, i) && fxd_join(v, i).gone < 0 ? TI_PLUS : 0));
        }
    }
    if (v->chains) {
        ui_text(&s, 8, ROW_TEXT(row), &UI_S, "CHAINS", UI_GREY, UI_BLACK);
        for (int i = 0; i < FX_CHAINS; i++) {
            char n[24]; struct fx_parts q = fx_parts(FXT_N + i, -1);
            fx_chain_name(n, sizeof n, q.tile[0], q.tile[1]);
            int cut = !strncmp(n, "REVERB", 6) ? 2 : 0;                  /* VERB+GATE: the whole name is too wide for a tile */
            tile(&s, p, &UI_S, i, row, i == FX_OWN ? "OWN" : n + cut, !v->why && v->chains > 0 && !v->step, !v->step && FXT_N + i == v->tile, 0, FXT_N + i == v->cur, 0);      /* its two are the green ones */
        }
        row++;
    }
    ui_text(&s, 8, ROW_TEXT(row), &UI_S, "ENDS WITH", UI_GREY, UI_BLACK);
    for (int i = 0; i < FXW_N; i++) tile(&s, p, &UI_B, i, row, FX_WAY_NAME[i], !v->why && !v->step, !v->why && i == v->way, v->ends == i + 1, v->cur == FXT_WAY + i, 0);
    int x = TILE_X + FXW_N * STEP_X + UI_GAP, any = v->on || v->cmine;                      /* the one key for off, and what it does with SHIFT */
    x = ui_text(&s, x, ROW_TEXT(row), &UI_S, any ? fxd_count(v) - (v->color[0] && !v->cmine) > 1 ? "FX ON/OFF: all off" : "FX ON/OFF: off" : "FX ON/OFF: on", UI_GREY, UI_BLACK) + 2 * UI_GAP;
    ui_text(&s, x, ROW_TEXT(row), &UI_S, "with SHIFT: as marked", v->why ? UI_DIM : UI_GREY, UI_BLACK);
    controls(&s, v, p->bar); hints(&s, v);
}
static void page(void) { pthread_mutex_lock(&g_mx); (!g_show.deck ? fx_draw_page : g_show.swap.on ? fx_swap_page : g_show.all ? fx_all_page : fx_deck_page)(&g_show, g_px); pthread_mutex_unlock(&g_mx); }
/* over the player's own Beat FX column, box for box, from the name down to BEAT: there it says TRANS and a length, whatever of ours plays */
static void mid(const ui_surface *s, int y, const ui_font *f, const char *t, uint16_t c)
{
    if (ui_text_w(f, t) > PANEL_W) f = &UI_S;
    ui_text(s, (PANEL_W - ui_text_w(f, t)) / 2, y - f->cap / 2, f, t, c, UI_BLACK);
}
static void panel(void)
{
    static const int16_t EDGE[] = { 33, 40, 85, 92, 157, 164 };          /* the player's boxes end and begin there */
    const ui_surface s = { g_panel, PANEL_W, PANEL_H }; char t[24];
    pthread_mutex_lock(&g_mx);
    const struct fx_show *v = &g_show;
    ui_fill(&s, 0, 0, PANEL_W, PANEL_H, UI_BLACK);
    for (unsigned i = 0; i < sizeof EDGE / sizeof *EDGE; i++) ui_fill(&s, 0, EDGE[i], PANEL_W, 1, UI_RGB(91, 96, 102));
    if (fxd_chain(v)) {                                  /* both names, in their order */
        struct fx_parts p = parts_of(v); uint16_t c = v->on ? UI_GREEN : UI_WHITE;
        mid(&s, 10, &UI_S, FX_SHORT[(int)p.tile[0]], c); snprintf(t, sizeof t, "+ %s", FX_SHORT[(int)p.tile[1]]); mid(&s, 25, &UI_S, t, c);
    } else mid(&s, 17, &UI_B, fxd_name(v, t, sizeof t), v->on ? UI_GREEN : UI_WHITE);
    mid(&s, 53, &UI_S, "CH SELECT", UI_GREY);
    for (int i = 0; i < 5; i++) if (CHANNEL[i].ch == v->ch) mid(&s, 71, &UI_B, CHANNEL[i].name, channel_ink(CHANNEL[i].ch));
    if (v->manual && v->on) {                        /* "SPEED 1/8", or that and "TRIPLET" under it */
        const char *n = fx_speed_name(v->speed, (float)v->bpm_x10 / 10.f), *more = strchr(n, ' ');
        mid(&s, 102, &UI_S, "BROWSE:", UI_GREY);
        snprintf(t, sizeof t, "SPEED %.*s", more ? (int)(more - n) : (int)strlen(n), n); mid(&s, 117, &UI_S, t, UI_WHITE);
        if (more) mid(&s, 132, &UI_S, more + 1, UI_WHITE);
    } else {
        mid(&s, 105, &UI_S, "TEMPO", UI_GREY);
        if (v->hide) snprintf(t, sizeof t, "---"); else snprintf(t, sizeof t, "%u.%u BPM", v->bpm_x10 / 10u, v->bpm_x10 % 10u);
        mid(&s, 123, &UI_B, t, UI_WHITE);
    }
    if (fxd_gate(v) >= 0) fxd_steps(&s, 8, 142, PANEL_W - 16, 9, v, fxd_gate(v), v->on ? UI_GREEN : UI_GREY);
    if (v->waits && v->on) { mid(&s, 171, &UI_S, "TURN LEVEL", UI_WHITE); mid(&s, 186, &UI_S, "to 0 first", UI_WHITE); }
    else if (fxd_chain(v)) {                             /* whose BEAT it is */
        char k[24]; int who = fxd_beat_for(v, k, sizeof k);
        mid(&s, 171, &UI_S, who > 1 ? "BOTH" : FX_SHORT[(int)parts_of(v).tile[who]], UI_GREY);
        if (fxd_beat(v)) mid(&s, 186, &UI_S, fxd_beat(v), UI_WHITE);
    } else if (fxd_beat(v)) mid(&s, 180, &UI_B, fxd_beat(v), UI_WHITE);
    pthread_mutex_unlock(&g_mx);
}
static void low(void)
{
    const ui_surface s = { g_small, W, LOW_H }; char t[40];
    pthread_mutex_lock(&g_mx);
    int y = (LOW_H - UI_S.cap) / 2, x;
    ui_fill(&s, 0, 0, W, LOW_H, UI_BLACK);
    x = ui_text(&s, UI_GAP, y, &UI_S, fxd_name(&g_show, t, sizeof t), UI_GREEN, UI_BLACK) + 2 * UI_GAP;
    speed_says(&g_show, t, sizeof t);
    x = ui_text(&s, x, y, &UI_S, t, UI_WHITE, UI_BLACK) + 2 * UI_GAP;
    fxd_steps(&s, x, y - 1, 160, UI_S.cap + 2, &g_show, fxd_gate(&g_show), g_show.on ? UI_GREEN : UI_GREY);
    pthread_mutex_unlock(&g_mx);
}
const rrp_view FX_VIEW[] = {
    [FXV_PAGE]  = { W, H, 2, 480 - H, 255, g_px, page, "FX page", 1 },
    [FXV_TOP]   = { W, H, 2, 45, 255, g_px, page, "FX page", 1 },
    [FXV_FULL]  = { 800, 480, 0, 0, 255, fx_full_px, fx_full_page, "FX page, full screen", 1 },
    [FXV_PANEL] = { PANEL_W, PANEL_H, 694, 42, 255, g_panel, panel, "FX panel", 1 },
    [FXV_LOW]   = { W, LOW_H, 2, 480 - LOW_H, 255, g_small, low, "FX speed", 1 },
};
void fxd_now(struct fx_show *o) { pthread_mutex_lock(&g_mx); *o = g_show; pthread_mutex_unlock(&g_mx); }
int xrr_fxpage_says(char *o, size_t cap)
{
    pthread_mutex_lock(&g_mx);
    int ours = fxd_def(&g_show) && g_show.picks; const char *t = ours ? fxd_beat(&g_show) : NULL;
    if (ours && g_show.waits && g_show.on) t = "LEVEL to 0";
    if (ours) snprintf(o, cap, "%s", t ? t : "");
    pthread_mutex_unlock(&g_mx);
    return ours;
}
int fx_spins(void);                      /* fx_play.c: a BACKSPIN runs */
XRR_MAY_LACK(fx_spins);
int xrr_fxpage_chain(char *o, size_t cap)
{
    pthread_mutex_lock(&g_mx);
    int is = fxd_chain(&g_show), spins = fx_spins && fx_spins();
    if (spins) snprintf(o, cap, "BACKSPIN"); else if (is) fxd_name(&g_show, o, cap);
    pthread_mutex_unlock(&g_mx);
    return is || spins;
}
int fx_draw_put(const struct fx_show *s)
{
    pthread_mutex_lock(&g_mx);
    int changed = memcmp(&g_show, s, sizeof *s) != 0;
    memcpy(&g_show, s, sizeof *s);
    pthread_mutex_unlock(&g_mx);
    return changed;
}
