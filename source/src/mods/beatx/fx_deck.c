/* fx_deck.c -- ExtendRR: the FX page WITH DECKS (fx_page_size = with decks, as delivered), drawn.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Both decks stay in sight above it: ours (../cdjview/cdjview_top.c), or the player's own two waveforms where its screen is on.
 * Three things from the top: the 8 tiles of a bank, lying as the 8 pads lie on the unit, four for deck 1 and four for deck 2 (fx_bank.c);
 * what is on, large; and at most three hints. Over the tiles stands who has the pads now (fx_pads.c). A side whose pads are not effects has
 * hollow tiles: the knob still reaches them.
 * Green is what sounds, and nothing else. White: chosen. A white line under a tile: what FX ON/OFF switches on, or how SHIFT + FX ON/OFF ends it.
 */
#include "../../core/xrr.h"
#include "fx_draw.h"
#include "fx_btn.h"
#include "fx_pads.h"

#define W      FX_PAGE_W
#define H      FX_PAGE_H
#define EDGE   8
#define SIDE_W 384                                   /* the four of one deck */
#define TILE_W 90
#define TILE_Y 29
#define TILE_H 56
#define NOW_Y  96                                    /* what is on */
#define FOOT_Y 168
#define DIAL_X 58
#define NAME_X 120
#define BEAT_X 476
#define CH_X   652

const char *fxd_tile_name(const struct fx_show *v, int c, char *o, size_t cap)
{
    struct fx_parts p;
    if (c < FXT_N) return FX_TILE[c].name;
    if (c == FXT_N + FX_OWN) return "YOUR OWN";
    if (c < FXT_WAY) { p = fx_parts(c, -1); snprintf(o, cap, "%s+ %s", FX_SHORT[(int)p.tile[0]], FX_SHORT[(int)p.tile[1]]); return o; }
    if (c < FXT_SET) return FX_WAY_NAME[c - FXT_WAY];
    if (c < FXT_COLOR) return v->row >= 0 && c - FXT_SET < v->rows ? FX_LIST[(int)v->row].pick[c - FXT_SET] : "";
    if (c < FXT_CFX) return "ALL OFF";
    if (c < FXT_GUEST) return v->col[c - FXT_CFX];
    const struct fx_guest_bank *g; int i = fxd_tiles_of(v, c, &g);
    return g->tile[i].name;
}
int fxd_tile_is(const struct fx_show *v, int c)          /* FXG_ON: it sounds; FXG_CANNOT: not possible now */
{
    if (c >= FXT_GUEST) { const struct fx_guest_bank *g; int i = fxd_tiles_of(v, c, &g); return g->tile[i].is; }
    if (v->step) return c < FXT_N && fx_chain_can(v->step == 1 ? c : v->first, v->step == 1 ? -1 : c) ? FXG_IDLE : FXG_CANNOT;
    if (c < FXT_N) return fxd_lit(v, c) ? FXG_ON : !v->why || (v->why < FXS_NO_TYPES && FX_TILE[c].stock) ? FXG_IDLE : FXG_CANNOT;
    if (c < FXT_WAY) return v->on && c == v->tile ? FXG_ON : !v->why && v->chains > 0 ? FXG_IDLE : FXG_CANNOT;
    if (c >= FXT_CFX) return v->con == c - FXT_CFX + 1 ? FXG_ON : v->step ? FXG_CANNOT : FXG_IDLE;
    if (c >= FXT_WAY && c < FXT_SET && v->ends == c - FXT_WAY + 1) return FXG_ON;
    return c == FXT_OFF ? fxd_count(v) ? FXG_IDLE : FXG_CANNOT : v->why ? FXG_CANNOT : FXG_IDLE;
}
const char *fxd_way_says(const struct fx_show *v)
{
    if (v->cur == FXT_WAY + FXW_BACKSPIN) return "Pad: the song spins back, then plays on in time";
    if (v->cur == FXT_WAY + FXW_ECHO) return v->on ? "Hold the pad: the song leaves as an echo. Let go: it is back" : "No BEAT FX is on for ECHO OUT to end";
    return fxd_count(v) ? "Pad: all effects off at once" : "Nothing is on for CUT to end";
}
int fxd_unturned(const struct fx_show *v) { return v->color[0] && v->ckon && !v->ck[0] && !v->ck[1]; }
int fxd_by_color(const struct fx_show *v)
{
    int c = v->cur; if (v->on || v->color[0]) return !v->on;
    return (c >= FXT_CFX && c < FXT_GUEST) || (c >= FXT_BTN + FXBT_COLOR && c < FXT_BTN + FXBT_BEAT);
}
int fxd_calls(const struct fx_show *v, int c)
{
    if (c >= FXT_BTN) return 0;
    if (c >= FXT_SNAP) return strcmp(v->snap.tile[c - FXT_SNAP].name, "KEEP") != 0;
    return c < FXT_N && v->hold && (v->on || v->gone.is) && c != v->hold - 1 && !v->step && fxd_tile_is(v, c) == FXG_IDLE && fxd_join(v, c).gone < 0;
}
int fxd_tile_set(const struct fx_show *v, int c)        /* what FX ON/OFF switches on, how it ends, the pattern it has */
{
    if (v->step) return v->step == 2 && c == v->first;
    return c < FXT_WAY ? fxd_set(v, c) : c < FXT_SET ? c - FXT_WAY == v->way : c < FXT_COLOR && c - FXT_SET == v->row_at;
}
/* a name in the middle of a tile, in one line or cut at its space into two */
void fxd_words(const ui_surface *s, int x, int y, int w, int h, const char *t, int below, uint16_t c, uint16_t bg)      /* below: a word stands under it, 2 = the smaller letters in any case */
{
    const char *cut = strchr(t, ' '); const ui_font *f = &UI_M; char a[16];
    if (!cut) { if (below > 1 || ui_text_w(f, t) > w - 8) f = &UI_B; ui_text(s, x + (w - ui_text_w(f, t)) / 2, y + (h - f->cap) / 2, f, t, c, bg); return; }
    snprintf(a, sizeof a, "%.*s", (int)(cut - t), t); cut++;
    if (below || ui_text_w(f, a) > w - 8 || ui_text_w(f, cut) > w - 8) f = &UI_B;
    y += (h - 2 * f->cap - 5) / 2;
    ui_text(s, x + (w - ui_text_w(f, a)) / 2, y, f, a, c, bg); ui_text(s, x + (w - ui_text_w(f, cut)) / 2, y + f->cap + 5, f, cut, c, bg);
}
int fxd_goes_with(const struct fx_show *v, int c) { return c < FXT_N && v->on && !v->step && fxd_tile_is(v, c) == FXG_IDLE && fxd_join(v, c).gone < 0; }
int fxd_tile(const ui_surface *s, const struct fx_show *v, int i, int c, int y)
{
    int x = EDGE + (i > 3 ? W - 2 * EDGE - SIDE_W : 0) + (i & 3) * (TILE_W + 8); char n[32]; const char *t = c == FXT_NONE ? "" : fxd_tile_name(v, c, n, sizeof n);
    if (!t[0]) { ui_ring(s, x, y, TILE_W, TILE_H, UI_LINE, UI_BLACK); return 0; }
    int is = fxd_tile_is(v, c), on = is == FXG_ON, armed = is == FXG_ARMED, cursor = c == v->cur;
    uint16_t bg = on ? UI_GREEN : armed ? UI_AMBER : cursor ? FXD_SLATE : v->who[i > 3] == FXP_FX ? c < FXT_GUEST && fxd_calls(v, c) ? FXD_SLATE : FXD_REST : UI_BLACK;
    if (cursor) { ui_block(s, x, y, TILE_W, TILE_H, UI_WHITE, UI_BLACK); ui_block(s, x + 3, y + 3, TILE_W - 6, TILE_H - 6, bg, UI_WHITE); }
    else if (bg == UI_BLACK) ui_ring(s, x, y, TILE_W, TILE_H, FXD_SLATE, UI_BLACK);
    else ui_block(s, x, y, TILE_W, TILE_H, bg, UI_BLACK);
    fxd_words(s, x, y, TILE_W, TILE_H - (on || armed || c >= FXT_BTN ? 14 : 0), t, on || armed || c >= FXT_BTN, on || armed ? UI_BLACK : is == FXG_CANNOT ? UI_DIM : UI_WHITE, bg);
    char much[8]; int part = c < FXT_N ? fxd_part(v, c) : 100;
    snprintf(much, sizeof much, "%d %%", part);
    t = c >= FXT_BTN ? fx_btn_of(c - FXT_BTN) : !on ? "WAITS" : part < 100 || (v->hold && v->hold - 1 == c) ? much : "ON";      /* held: what TURN sets now */
    if (on || armed) ui_text(s, x + (TILE_W - ui_text_w(&UI_S, t)) / 2, y + TILE_H - 16, &UI_S, t, UI_BLACK, bg);
    else if (c >= FXT_BTN) ui_text(s, x + (TILE_W - ui_text_w(&UI_S, t)) / 2, y + TILE_H - 16, &UI_S, t, UI_GREY, bg);      /* which button it is */
    else if (fxd_tile_set(v, c)) ui_fill(s, x + 14, y + TILE_H - 7, TILE_W - 28, 2, UI_WHITE);
    int plus = !v->one && fxd_goes_with(v, c);       /* a tap adds it to what is on */
    if (plus) ui_text(s, x + TILE_W - 11, y + 3, &UI_S, "+", UI_WHITE, bg);
    return plus;
}
/* over the tiles: whose pads they are, and which bank this is */
static int whose(const ui_surface *s, int x, const char *t, int ours)
{
    int w = ui_text_w(&UI_S, t) + 14;
    if (ours) { ui_block(s, x, 4, w, 19, FXD_LIGHT, UI_BLACK); ui_text(s, x + 7, 8, &UI_S, t, UI_BLACK, FXD_LIGHT); }
    else ui_text(s, x + 2, 8, &UI_S, t, UI_GREY, UI_BLACK);
    return x + w + 4;
}
int fxd_banks(const struct fx_show *v, struct fx_bank *b)
{
    int n = (v->all ? fx_banks_sides : fx_banks)(b, v->more, v->colors, v->chains, v->rows, v->snap.name[0] != 0, v->btn.name[0] != 0, v->guest.name[0] != 0);
    if (n > 0 && v->guest.name[0]) b[n - 1].name = v->guest.name;
    return n;
}
const char *fxd_who(const struct fx_show *v, int d)      /* who has the pads of that side: "STEMS", "HOT CUE", NULL = the page */
{
    static const char *const WHO[] = { [FXP_SAMPLES] = "SAMPLES", [FXP_GROOVE] = "GROOVEBOX", [FXP_STEMS] = "STEMS", [FXP_DECK3] = "DECK 3" };
    return v->who[d] == FXP_FX ? NULL : v->who[d] == FXP_DECK3 && d ? "DECK 4" : v->who[d] ? WHO[v->who[d]] : v->mode[d];
}
static int sides(const struct fx_show *v, char t[2][40], int shorter)      /* whose each side is, in words; -> how wide */
{
    int w = 0;
    for (int d = 0; d < 2; d++) { snprintf(t[d], 40, shorter ? "PADS %d: %s" : "DECK %d PADS: %s", d + 1, fxd_who(v, d) ? fxd_who(v, d) : "EFFECTS"); w += ui_text_w(&UI_S, t[d]) + 18; }
    return w;
}
int fxd_whose(const ui_surface *s, const struct fx_show *v, int room)
{
    char t[2][40]; int x = EDGE;
    if (v->who[0] == FXP_FX && v->who[1] == FXP_FX) return whose(s, x, "PADS = EFFECTS", 1);
    if (EDGE + sides(v, t, 0) > room) sides(v, t, 1);
    for (int d = 0; d < 2; d++) x = whose(s, x, t[d], v->who[d] == FXP_FX);
    return x;
}
/* the bank that shows, large enough to find, between the ones SHIFT + TURN goes to; and where it stands among all */
static void head(const ui_surface *s, const struct fx_show *v)
{
    struct fx_bank b[FXB_MAX]; const int n = fxd_banks(v, b), at = v->bank < n ? v->bank : 0, lo = at ? at - 1 : 0, hi = at + 1 < n ? at + 1 : at; int x = W - EDGE - 6 * n;
    for (int i = 0; i < n; i++) ui_fill(s, x + 6 * i + 2, 11, 4, 4, i == at ? UI_WHITE : FXD_SLATE);
    x -= 12;
    for (int i = hi; i >= lo; i--) {
        const int from = ui_text_right(s, x, 8, &UI_S, b[i].name, i == at ? UI_WHITE : UI_GREY, UI_BLACK);
        if (i == at) ui_fill(s, from, 22, x - from, 2, UI_WHITE);
        x = from - 14;
    }
    fxd_whose(s, v, x);
}
static void label(const ui_surface *s, int x, int y, const char *t) { ui_text(s, x, y, &UI_S, t, UI_GREY, UI_BLACK); }
static const ui_font *fits(const char *t, int w) { return ui_text_w(&UI_L, t) <= w ? &UI_L : ui_text_w(&UI_M, t) <= w ? &UI_M : &UI_B; }
static void places(const ui_surface *s, int x, int y, int w, int n, int at)          /* a switch with n places: where it stands */
{
    int step = w / n;
    for (int i = 0; i < n; i++) ui_fill(s, x + i * step, y, step - 3, 4, i == at ? UI_WHITE : UI_LINE);
}
/* what is on, as large as there is room, and the controls that move it, under their names on the unit */
static void now(const ui_surface *s, const struct fx_show *v)
{
    static const char *const CH[5] = { "MIC", "AUX", "DECK 1", "DECK 2", "MASTER" }; static const int8_t OF[5] = { FXC_MIC, FXC_AUX, FXC_DECK1, FXC_DECK2, FXC_MASTER };      /* as the switch goes */
    const struct fx_def *f = fxd_def(v); const char *beat = fxd_beat(v), *t; char n[72], k[80] = ""; int many = fxd_count(v), w = BEAT_X - NAME_X - 10, runs = -1, ch = -1, y = NOW_Y;
    for (int i = 0; i < FXB_N && v->guest.name[0]; i++) if (v->guest.tile[i].is == FXG_ON || v->guest.tile[i].is == FXG_ARMED) runs = i;
    int color = runs < 0 && !v->ends && fxd_by_color(v);
    if (color) {                                     /* only the COLOR knobs play this */
        for (int d = 0; d < 2; d++) {
            int cx = DIAL_X - 25 + 50 * d, to = 50 + v->ck[d] / 2; char o[2] = { (char)('1' + d), 0 };
            fxd_ring(s, cx, y + 26, 22, to < 50 ? to : 50, to > 50 ? to : 50, UI_WHITE); ui_text(s, cx - ui_text_w(&UI_B, o) / 2, y + 26 - UI_B.cap / 2, &UI_B, o, UI_WHITE, UI_BLACK);
        }
        label(s, DIAL_X - ui_text_w(&UI_S, "COLOR knobs") / 2, y + 54, "COLOR knobs");
    } else {
        fxd_knob(s, DIAL_X, y + 30, 30, &UI_M, v->level, UI_WHITE);
        label(s, DIAL_X - ui_text_w(&UI_S, "LEVEL/DEPTH") / 2, y + 54, "LEVEL/DEPTH");
    }
    if (runs >= 0) {                                 /* somebody else's */
        t = v->guest.now[0] ? v->guest.now : v->guest.tile[runs].name;
        ui_text_fit(s, NAME_X, y + 4, w, fits(t, w), t, v->guest.tile[runs].is == FXG_ON && !v->guest.warn ? UI_GREEN : UI_AMBER, UI_BLACK);
    } else if (v->ends) ui_text(s, NAME_X, y + 4, &UI_L, FX_WAY_NAME[v->ends - 1], UI_GREEN, UI_BLACK);
    else if (many) { fxd_names(v, n, sizeof n); ui_text_fit(s, NAME_X, y + 4, w, fits(n, w), n, UI_GREEN, UI_BLACK); }
    else ui_text(s, NAME_X, y + 4, &UI_L, "NO EFFECT ON", UI_DIM, UI_BLACK);
    if (runs >= 0) snprintf(k, sizeof k, "FX ON/OFF: %s off", v->guest.tile[runs].name);
    else if (v->ends) snprintf(k, sizeof k, "%s", FXD_ENDS(v));
    else if (color && !v->cmine) snprintf(k, sizeof k, v->color[0] ? "its COLOR FX button: off" : "PUSH, a pad or its button: on");
    else if (color) snprintf(k, sizeof k, "FX ON/OFF: off");
    else if (v->on || v->cmine) snprintf(k, sizeof k, "FX ON/OFF: %s   with SHIFT: %s", many - (v->color[0] && !v->cmine) > 1 ? "all off" : "off", FX_WAY_NAME[v->way]);
    else if (v->tile >= 0) snprintf(k, sizeof k, "FX ON/OFF: %s on", fxd_name(v, n, sizeof n));
    ui_text_fit(s, NAME_X, y + 37, w, &UI_S, k, UI_GREY, UI_BLACK);
    k[0] = 0;
    if ((runs >= 0 || (v->cur >= FXT_GUEST && v->cur < FXT_SNAP)) && v->guest.knob[0]) snprintf(k, sizeof k, "%s", v->guest.knob);
    else if (v->aux[0]) snprintf(k, sizeof k, "AUX knob: %s", v->aux);
    else if (v->waits) snprintf(k, sizeof k, "%s", FXD_WAITS);
    else if (v->manual) snprintf(k, sizeof k, v->hand ? "TURN: how fast" : "PUSH on MANUAL, then TURN: how fast");
    else if (fxd_unturned(v)) snprintf(k, sizeof k, FXD_TURN, v->color);
    else if (v->on && v->color[0]) {                 /* two: whose knob is whose */
        struct fx_show o = *v; o.color[0] = 0; fxd_names(&o, n, sizeof n);
        snprintf(k, sizeof k, "LEVEL/DEPTH: %s   COLOR knobs: %s", n, v->color);
        if (ui_text_w(&UI_S, k) > w) snprintf(k, sizeof k, "COLOR knobs: %s", v->color);
    } else if (fxd_chain(v)) {                       /* two: whose BEAT it is, and what the other one keeps */
        int who = fxd_beat_for(v, n, sizeof n);
        snprintf(k, sizeof k, "BOTH EFFECTS, BEAT: %s%s%s", who > 1 ? "both" : FX_SHORT[fxd_tile_at(v, who)], n[0] ? "  " : "", n);
        if (n[0] && ui_text_w(&UI_S, k) > w) k[strlen(k) - strlen(n) - 2] = 0;      /* whole, or not at all */
    } else if (f && v->picks == 1) snprintf(k, sizeof k, "BEAT < > has no effect here");
    ui_text_fit(s, NAME_X, y + 54, w, &UI_S, k, UI_WHITE, UI_BLACK);
    if (f == &FX_LIST[FXL_NOISE_UP]) { ui_fill(s, NAME_X, y + 30, w, 3, UI_LINE); ui_fill(s, NAME_X, y + 30, w * (v->on ? v->far : 0) / 100, 3, UI_WHITE); }
    if (v->manual && v->hand) beat = fx_speed_name(v->speed, (float)v->bpm_x10 / 10.f);
    label(s, BEAT_X, y, v->manual && v->hand ? "SPEED" : "BEAT < >");
    if (color || !beat || !beat[0]) beat = "--";
    w = CH_X - BEAT_X - 20;
    ui_text_fit(s, BEAT_X, y + 20, w, fits(beat, w), beat, UI_WHITE, UI_BLACK);
    if (color) ;                                     /* BEAT < > and CH SELECT have no part in it */
    else if (fxd_gate(v) >= 0) fxd_steps(s, BEAT_X, y + 50, w, 14, v, fxd_gate(v), v->on ? UI_WHITE : UI_GREY);
    else if (f && v->picks > 1) places(s, BEAT_X, y + 52, w, v->picks, v->beat);
    else if (v->beat >= 0) places(s, BEAT_X, y + 52, w, FX_LENGTHS, v->beat);
    for (int i = 0; i < 5 && !color; i++) if (OF[i] == v->ch) ch = i;
    label(s, CH_X, y, "CH SELECT");
    t = ch < 0 ? "--" : CH[ch]; w = W - EDGE - CH_X;
    ui_text(s, CH_X, y + 20, fits(t, w), t, UI_WHITE, UI_BLACK);
    if (!color) places(s, CH_X, y + 52, w, 5, ch);
}
/* the knob chose last: what PUSH does with it */
static const char *push_does(const struct fx_show *v, char *o, size_t cap)
{
    int c = v->cur;
    if (c >= FXT_SET && c < FXT_COLOR && v->row >= 0 && FX_LIST[v->row].manual && FX_LIST[v->row].manual == c - FXT_SET) return "set it, then TURN: how fast";
    if (c >= FXT_SET && c < FXT_COLOR) return c - FXT_SET == v->row_at ? "already set" : "set it";
    if (c >= FXT_WAY && c < FXT_SET) return c - FXT_WAY == v->way ? "already set for SHIFT + FX ON/OFF" : "set for SHIFT + FX ON/OFF";
    if (c == FXT_OFF) return "all off";
    if (c >= FXT_CFX && c < FXT_GUEST) return fxd_tile_is(v, c) == FXG_ON ? "switch it off" : "on, use the COLOR knobs";
    if (c == FXT_N + FX_OWN && v->own < 0) return "choose two effects";
    if (c >= FXT_BTN) return "change it";
    if (c >= FXT_SNAP) return v->snap.knob;
    return fxd_tile_is(v, c) == FXG_ON ? "switch it off" : c >= FXT_GUEST ? "start it" : fxd_push(v, c, o, cap);
}
void fxd_foot(const ui_surface *s, const struct fx_show *v, int plus)      /* plus: a tile in sight goes with what is on */
{
    static const char *const SAYS[] = { NULL, "Not enough memory for the " XRR_PRODUCT " effects. The stock effects work.", "The " XRR_PRODUCT " effects are switched off (beatx = off). The stock effects work.",
        "Beat FX types are switched off (rrfx = off): nothing can be chosen here.", "Beat FX is set to STOCK. To choose here: MENU > Beat FX, any effect." };
    int x = EDGE, y = FOOT_Y + 5, c = v->cur, own = c == FXT_N + FX_OWN; char t[96] = "", o[40]; const char *said = v->why ? SAYS[v->why] : v->guest.warn > 1 ? v->guest.help : v->btn.warn ? v->btn.help : v->said;
    ui_fill(s, 0, FOOT_Y - 1, W, 1, UI_LINE);
    if (!v->why && !v->said[0] && v->chains < 0 && c >= FXT_N && c < FXT_WAY) said = "Not enough memory for two effects. One at a time works.";
    if (said[0]) { ui_fill(s, 0, FOOT_Y, W, H - FOOT_Y, FXD_SLATE); ui_text_fit(s, x, y, W - 2 * EDGE, &UI_S, said, UI_WHITE, FXD_SLATE); return; }
    if (v->manual && v->hand) {
        ui_text(s, x, y, &UI_S, "TURN: how fast   PUSH: choose effects again", UI_WHITE, UI_BLACK);
        ui_text_right(s, W - EDGE, y, &UI_S, "BEAT <: a pattern again", UI_GREY, UI_BLACK); return;
    }
    if (v->hold) {                                   /* its pad is down: the knob and BEAT are for that one */
        int f = FX_TILE[v->hold - 1].ours, no = f >= 0 && FX_LIST[f].picks == 1; char all[128];
        snprintf(all, sizeof all, v->gone.is ? "%s is off.   TURN: on again, strength%s   another pad: both on" : "%s alone:   TURN: strength%s   another pad: both on", FX_TILE[v->hold - 1].name, no ? "" : "   BEAT < >: beat");
        ui_text_fit(s, x, y, W - 2 * EDGE, &UI_S, all, UI_WHITE, UI_BLACK); return;
    }
    int end = ui_text_right(s, W - EDGE, y, &UI_S, v->track[0] && !v->step ? v->track : "BACK: back", UI_GREY, UI_BLACK) - 24;
    const char *more = own && v->own >= 0 ? "SHIFT + PUSH: choose two again" : c >= FXT_SNAP && c < FXT_BTN && v->knob && strcmp(v->snap.tile[c - FXT_SNAP].name, "KEEP") ? "SHIFT + PUSH: empty it" : v->all ? "SHIFT + TURN: next row" : "SHIFT + TURN: more effects";
    if (!v->step) { end -= ui_text_w(&UI_S, more); label(s, end, y, more); end -= 24; }
    if (v->step == 1) snprintf(t, sizeof t, "YOUR OWN, 1 of 2: which effect is first?");
    else if (v->step) snprintf(t, sizeof t, "YOUR OWN, 2 of 2: which effect follows %s?", FX_SHORT[v->first]);
    else if (c >= FXT_BTN) snprintf(t, sizeof t, "%s", v->btn.help);
    else if (c >= FXT_SNAP && !v->knob) snprintf(t, sizeof t, "%s", v->snap.help);
    else if (c >= FXT_GUEST && c < FXT_SNAP && v->guest.help[0]) snprintf(t, sizeof t, "%s", v->guest.help);
    else if (v->knob || (v->who[0] != FXP_FX && v->who[1] != FXP_FX)) snprintf(t, sizeof t, "TURN: choose   PUSH: %s%s", push_does(v, o, sizeof o), v->one && fxd_goes_with(v, c) ? "   SHIFT + PUSH: both" : "");
    else if (v->all && c >= FXT_CFX && c < FXT_GUEST) snprintf(t, sizeof t, v->con == c - FXT_CFX + 1 ? "Tap again: off   COLOR 1 and 2: how much" : "Tap a pad: on   Hold it: only while you hold");
    else if (c >= FXT_CFX && c < FXT_GUEST) snprintf(t, sizeof t, v->con == c - FXT_CFX + 1 ? "The COLOR knob of each channel controls it" : "Pad: on. The COLOR knob of each channel controls it");
    else if (c >= FXT_WAY && c < FXT_SET) snprintf(t, sizeof t, "%s", fxd_way_says(v));
    else {
        const char *w = !v->one ? plus ? "A pad with + plays together with this effect" : "Pad: on, again: off. Hold: on until you let go"
            : v->all ? v->on ? "Tap again: off   Hold one, tap another: both" : "Tap a pad: on   Hold it: only while you hold"
            : v->on ? "Two at once: hold a pad, tap another" : "Pad: one effect, again: off. Two pads: both";
        snprintf(t, sizeof t, "%s", w);
    }
    ui_text_fit(s, x, y, end - x, &UI_S, t, UI_WHITE, UI_BLACK);
}
/* Any thread that owns px, W x H */
void fx_deck_page(const struct fx_show *v, uint16_t *px)
{
    const ui_surface s = { px, W, H }; struct fx_bank b[FXB_MAX]; int n = fxd_banks(v, b);
    ui_fill(&s, 0, 0, W, H, UI_BLACK); ui_fill(&s, 0, 0, W, 1, UI_CYAN);
    head(&s, v);
    int plus = 0; for (int i = 0; i < FXB_N; i++) plus |= fxd_tile(&s, v, i, b[v->bank < n ? v->bank : 0].cell[i], TILE_Y);
    now(&s, v); fxd_foot(&s, v, plus);
}
