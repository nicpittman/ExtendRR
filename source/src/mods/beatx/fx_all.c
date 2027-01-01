/* fx_all.c -- ExtendRR: the FX page with ALL EFFECTS in sight (fx_page_size = all effects, as delivered), drawn.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Both decks stay above it. Every effect has a tile: the COLOR FX in the four columns at the left, the BEAT FX in the four at the right, as
 * their controls lie on the unit, and as the pads of deck 1 and of deck 2 do. The pads play one row: it is twice as high as the others and
 * bright, and PADS stands before it. SHIFT + TURN, or TURN past its end, goes to the next. An effect that is on is green in whatever row it is.
 * PAIRS, the patterns of TRANS GATE, SNAPSHOTS and BUTTONS are rows too, after these. Each is alone on the page while one is in it, with large
 * tiles as WITH DECKS has them (fx_deck.c); until then their names stand at the top right.
 * Under the rows, always at the same place, what is on: at the left the COLOR FX and both COLOR knobs, at the right the BEAT FX, LEVEL/DEPTH,
 * BEAT < > and CH SELECT. Violet and blue only repeat what the side says: the page can be read without them.
 */
#include "../../core/xrr.h"
#include "fx_draw.h"
#include "fx_pads.h"

#define W      FX_PAGE_W
#define H      FX_PAGE_H
#define EDGE   8
#define HEAD_Y 4
#define ROW_Y  20
#define LOW    18                                    /* a row, and the one the pads play */
#define HIGH   38
#define ROWGAP 3
#define TILE_X 96
#define TILE_W 84
#define STEP   86
#define GAP    5                                     /* between deck 1's four and deck 2's */
#define BAR_Y  144                                   /* what is on, each half */
#define BAR_H  22
#define HALF   (W / 2)
#define NOW_Y  (BAR_Y + 5)
#define VIOLET UI_RGB(192, 140, 255)
#define BLUE   UI_RGB(111, 155, 255)
#define SMALL  UI_RGB(16, 20, 29)                    /* the ground of a tile that is not on the pads, and of the bars */

static int column(int i) { return TILE_X + i * STEP + (i > 3 ? GAP : 0); }
/* a name as a tile has room for it. What is on is said in full below the rows */
static const char *shorter(const char *t, char *o, size_t cap)
{
    static const char *const AS[][2] = { { "TRANS GATE", "GATE" }, { "NOISE RISER", "RISER" }, { "FILTER ECHO", "FILT ECHO" }, { "GATE COMP", "GATE+" }, { "BREAKDOWN", "BREAK" } };
    const char *rest = strchr(t, ' ');
    if (ui_text_w(&UI_S, t) <= TILE_W - 4) return t;
    for (unsigned i = 0; i < sizeof AS / sizeof *AS; i++) if (!strcmp(t, AS[i][0])) return AS[i][1];
    if (!rest) return t;
    snprintf(o, cap, "%c.%s", *t, rest); return o;           /* C. SWEEP */
}
/* what TURN, or the COLOR knobs, do with the one whose pad is held; NULL = its pad is not */
static const char *held(const struct fx_show *v, int i, int c, int on, char *o, size_t cap)
{
    if (!(v->held >> i & 1)) return NULL;
    if (c >= FXT_CFX && c < FXT_END) return on ? "COLOR 1/2" : "";
    if (!v->hold || v->hold - 1 != c) return "";
    if (v->gone.is) return "TURN: on";
    snprintf(o, cap, "%d %%", fxd_part(v, c)); return o;      /* the line below says TURN */
}
static int tile(const ui_surface *s, const struct fx_show *v, int y, int here, int i, int c)
{
    const int x = column(i), h = here ? HIGH : LOW; char n[32], o[24], k[16];
    const char *t = c == FXT_NONE ? "" : fxd_tile_name(v, c, n, sizeof n);
    if (!t[0]) return 0;
    const int is = fxd_tile_is(v, c), on = is == FXG_ON, armed = is == FXG_ARMED, cursor = c == v->cur,
        pads = here && v->who[i > 3] == FXP_FX, plus = !v->one && fxd_goes_with(v, c);
    const char *hand = pads ? held(v, i, c, on, k, sizeof k) : NULL;
    const uint16_t bg = on ? UI_GREEN : armed ? UI_AMBER : pads ? cursor || hand || fxd_calls(v, c) ? FXD_SLATE : FXD_REST : SMALL,
        ink = on || armed ? UI_BLACK : is == FXG_CANNOT ? UI_DIM : here ? UI_WHITE : UI_GREY;
    ui_fill(s, x, y, TILE_W, h, bg);
    if (here && !pads) ui_outline(s, x, y, TILE_W, h, 1, FXD_SLATE);      /* the knob reaches it, a pad does not */
    if (here) ui_fill(s, x, y, TILE_W, 3, i > 3 ? BLUE : c >= FXT_WAY && c <= FXT_OFF ? UI_GREY : VIOLET);
    if (hand) ui_outline(s, x, y, TILE_W, h, 3, UI_WHITE);
    else if (cursor) ui_outline(s, x, y, TILE_W, h, v->knob ? 2 : 1, v->knob ? UI_WHITE : FXD_FRAME);
    if (hand && hand[0]) {
        t = shorter(t, o, sizeof o); ui_text(s, x + (TILE_W - ui_text_w(&UI_S, t)) / 2, y + 7, &UI_S, t, ink, bg);
        ui_text(s, x + (TILE_W - ui_text_w(&UI_S, hand)) / 2, y + 22, &UI_S, hand, ink, bg);
    } else if (here) fxd_words(s, x, y + 3, TILE_W, h - 4, t, 2, ink, bg);
    else {
        t = shorter(t, o, sizeof o);
        const int w = ui_text_w(&UI_S, t), room = TILE_W - (plus ? 9 : 0);      /* the + stands beside the name */
        ui_text_fit(s, x + (w < room - 4 ? (room - w) / 2 : 2), y + (LOW - UI_S.cap) / 2, room - 2, &UI_S, t, ink, bg);
    }
    if (on && !hand && c < FXT_N && fxd_part(v, c) < 100) ui_fill(s, x + 6, y + h - 4, (TILE_W - 12) * fxd_part(v, c) / 100, 2, UI_BLACK);      /* not all of it */
    else if (!on && !armed && !hand && fxd_tile_set(v, c)) ui_fill(s, x + 12, y + h - (here ? 3 : 1), TILE_W - 24, here ? 2 : 1, UI_WHITE);
    if (plus) ui_fill(s, x + TILE_W - 8, y + (here ? 8 : 5), 5, 1, UI_WHITE), ui_fill(s, x + TILE_W - 6, y + (here ? 6 : 3), 1, 5, UI_WHITE);
    return plus;
}
static const char *brief(const char *t) { return !strcmp(t, "SNAPSHOTS") ? "SNAPS" : t; }
static int grid(const ui_surface *s, const struct fx_show *v, const struct fx_bank *b, int n, int at)
{
    static const char *const NAME[2] = { "COLOR FX", "BEAT FX" }; static const uint16_t INK[2] = { VIOLET, BLUE };
    int plus = 0, y = ROW_Y, x = W - EDGE, from = 0;
    for (int d = 0; d < 2; d++) {
        const char *who = fxd_who(v, d); char t[48];
        snprintf(t, sizeof t, who ? "DECK %d PADS: %s" : "DECK %d PADS", d + 1, who ? who : "");
        from = ui_text(s, column(4 * d), HEAD_Y, &UI_S, NAME[d], INK[d], UI_BLACK) + 10;
        from = ui_text(s, from, HEAD_Y, &UI_S, t, who ? UI_GREY : UI_WHITE, UI_BLACK) + 14;
    }
    int first = 0; while (first < n && b[first].grid) first++;
    int more = n; for (int w = 0; more > first; more--, w = 0) { for (int i = first; i < more; i++) w += ui_text_w(&UI_S, brief(b[i].name)) + 12; if (w <= x - from + 12) break; }
    for (int i = more; i-- > first;) x = ui_text_right(s, x, HEAD_Y, &UI_S, brief(b[i].name), UI_GREY, UI_BLACK) - 12;      /* where SHIFT + TURN goes after these */
    for (int r = 0; r < n && b[r].grid; r++) {
        const int here = r == at, h = here ? HIGH : LOW, ours = v->who[0] == FXP_FX || v->who[1] == FXP_FX;
        if (here) {
            ui_fill(s, EDGE, y, 80, h, ours ? FXD_LIGHT : FXD_REST);
            ui_text(s, EDGE + 8, y + (h - UI_B.cap) / 2, &UI_B, ours ? "PADS" : "KNOB", ours ? UI_BLACK : UI_WHITE, ours ? FXD_LIGHT : FXD_REST);
        } else if (!strncmp(b[r].name, "END", 3)) ui_text(s, EDGE, y + (h - UI_S.cap) / 2, &UI_S, "END", UI_GREY, UI_BLACK);
        for (int i = 0; i < FXB_N; i++) plus |= tile(s, v, y, here, i, b[r].cell[i]);
        y += h + ROWGAP;
    }
    return plus;
}
/* PAIRS, PATTERN, SNAPSHOTS, BUTTONS: alone, in the place of the rows */
static int alone(const ui_surface *s, const struct fx_show *v, const struct fx_bank *b, int n, int at)
{
    static const struct { const char *name, *says; } SAYS[] = { { "PAIRS", "Two effects, one after the other" }, { "PATTERN", "How TRANS GATE chops the song" },
        { "SNAPSHOTS", "The effects as they are now, kept on a pad" }, { "BUTTONS", "What the COLOR FX and BEAT FX buttons play" } };
    int plus = 0, x = W - EDGE, w;
    for (int i = n; i-- > 0;) if (!b[i].grid && i != at) x = ui_text_right(s, x, HEAD_Y + 4, &UI_S, b[i].name, UI_GREY, UI_BLACK) - 12;
    ui_text_right(s, x, HEAD_Y + 4, &UI_S, "EFFECTS", UI_GREY, UI_BLACK);
    fxd_whose(s, v, x - 80);
    w = ui_text(s, EDGE, 38, &UI_M, b[at].name, UI_WHITE, UI_BLACK);
    for (unsigned i = 0; i < sizeof SAYS / sizeof *SAYS; i++) if (!strcmp(SAYS[i].name, b[at].name)) ui_text(s, w + 14, 42, &UI_S, SAYS[i].says, UI_GREY, UI_BLACK);
    for (int i = 0; i < FXB_N; i++) plus |= fxd_tile(s, v, i, b[at].cell[i], 70);
    return plus;
}
/* What plays a Beat FX and an effect of ours, ends at x: LEVEL/DEPTH, BEAT < >, CH SELECT. The narrower, the fewer words: the values stay. -> where it begins */
static int beat_knobs(const ui_surface *s, int x, int room, const struct fx_show *v)
{
    static const char *const CH[5] = { "MIC", "AUX", "DECK 1", "DECK 2", "MASTER" }; static const int8_t OF[5] = { FXC_MIC, FXC_AUX, FXC_DECK1, FXC_DECK2, FXC_MASTER };
    const char *beat = fxd_beat(v), *is[3], *key[3]; char k[16]; int w = 0, less, steps = 0;
    is[2] = "--"; for (int i = 0; i < 5; i++) if (OF[i] == v->ch) is[2] = CH[i];
    if (fxd_def(v) && v->picks == 1) beat = "not used";
    if (v->waits) snprintf(k, sizeof k, "to 0 first"); else snprintf(k, sizeof k, "%d %%", v->level);
    is[0] = k; is[1] = beat && beat[0] ? beat : "--";
    for (less = 0; less < 5; less++) {
        key[0] = less < 1 ? "LEVEL/DEPTH" : less < 4 ? "LEVEL" : ""; key[1] = strstr(is[1], "BEAT") || less > 3 ? "" : "BEAT";
        key[2] = less < 3 ? "CH" : ""; steps = fxd_gate(v) >= 0 && less < 2 ? 76 : 0; w = steps;
        for (int i = 0; i < 3; i++) w += (key[i][0] ? ui_text_w(&UI_S, key[i]) + 5 : 0) + ui_text_w(&UI_B, is[i]) + (i ? 14 : 0);
        if (w <= room) break;
    }
    for (int i = 3; i-- > 0;) {
        x = ui_text_right(s, x, NOW_Y, &UI_B, is[i], UI_WHITE, SMALL);
        if (key[i][0]) x = ui_text_right(s, x - 5, NOW_Y + UI_B.cap - UI_S.cap, &UI_S, key[i], UI_GREY, SMALL);
        if (i == 1 && steps) { x -= steps; fxd_steps(s, x, NOW_Y - 1, 68, 13, v, fxd_gate(v), v->on ? UI_WHITE : UI_GREY); }
        if (i) x -= 14;
    }
    return x;
}
static void bar(const ui_surface *s, int right)
{
    ui_fill(s, right ? HALF + 2 : EDGE, BAR_Y, HALF - EDGE - 2, BAR_H, SMALL); ui_fill(s, right ? HALF + 2 : EDGE, BAR_Y, 4, BAR_H, right ? BLUE : VIOLET);
}
/* the COLOR FX, and where both COLOR knobs stand */
static void now_color(const ui_surface *s, const struct fx_show *v)
{
    const int end = HALF - 10; int x = EDGE + 18; const char *t = v->color[0] ? v->color : "COLOR: none",
        *k = v->aux[0] ? v->aux : !v->color[0] ? "the COLOR knobs play it" : fxd_unturned(v) ? "TURN A COLOR KNOB" : "COLOR knobs";
    bar(s, 0);
    for (int d = 0; d < 2; d++, x += 26) {
        const int to = 50 + v->ck[d] / 2; const char n[2] = { (char)('1' + d), 0 };
        fxd_ring(s, x, BAR_Y + BAR_H / 2 + 1, 10, to < 50 ? to : 50, to > 50 ? to : 50, v->color[0] ? UI_GREEN : UI_WHITE);
        ui_text(s, x - ui_text_w(&UI_S, n) / 2, NOW_Y + 1, &UI_S, n, UI_WHITE, SMALL);
    }
    x -= 8; const int w = ui_text_w(&UI_S, k); int tw = ui_text_w(&UI_M, t);
    if (v->aux[0] && x + tw + 12 + w > end) { ui_text_fit(s, x, NOW_Y - 2, end - x, &UI_B, k, UI_WHITE, SMALL); return; }      /* no room for both: as long as the knob turns, what it does */
    ui_text_fit(s, x, NOW_Y - 2, end - x, x + tw <= end ? &UI_M : &UI_B, t, v->color[0] ? UI_GREEN : UI_DIM, SMALL);
    if (x + tw + 12 + w <= end) ui_text_right(s, end, NOW_Y + 1, &UI_S, k, v->aux[0] ? UI_WHITE : fxd_unturned(v) ? v->flash ? UI_WHITE : UI_DIM : UI_GREY, SMALL);
}
/* the BEAT FX, one or two, and the controls that play it */
static void now_beat(const ui_surface *s, const struct fx_show *v)
{
    struct fx_show o = *v; const int x = HALF + 32, end = W - EDGE - 8; const char *t; char n[72]; int runs = -1; uint16_t c = UI_GREEN;
    bar(s, 1); o.color[0] = 0;
    fxd_ring(s, HALF + 18, BAR_Y + BAR_H / 2 + 1, 10, 0, v->level, v->on ? UI_GREEN : UI_WHITE);
    for (int i = 0; i < FXB_N && v->guest.name[0]; i++) if (v->guest.tile[i].is == FXG_ON || v->guest.tile[i].is == FXG_ARMED) runs = i;
    if (v->manual && v->hand) {                      /* MANUAL has the knob: how fast, large */
        const int w = ui_text(s, x, NOW_Y - 2, &UI_M, "TURN: ", v->on ? UI_GREEN : UI_GREY, SMALL);
        ui_text_fit(s, w, NOW_Y - 2, end - w, &UI_M, fx_speed_name(v->speed, (float)v->bpm_x10 / 10.f), UI_WHITE, SMALL); return;
    }
    if (runs >= 0) { t = v->guest.now[0] ? v->guest.now : v->guest.tile[runs].name; if (v->guest.tile[runs].is == FXG_ARMED || v->guest.warn) c = UI_AMBER; }
    else if (v->ends) t = FX_WAY_NAME[v->ends - 1];
    else if (v->on) {
        fxd_names(&o, n, sizeof n); t = n;
        char *g = strchr(n, '+') ? strstr(n, "TRANS GATE") : NULL; if (g) memmove(g, g + 6, strlen(g + 6) + 1);      /* two of them: GATE, as on its tile */
    }
    else { t = "BEAT: none"; c = UI_DIM; }
    const char *k = runs >= 0 ? v->guest.knob : v->ends ? FXD_ENDS(v) : v->waits ? FXD_WAITS : v->manual ? "PUSH on MANUAL, then TURN" : NULL;      /* it stands in the place of the controls */
    const ui_font *f = ui_text_w(&UI_M, t) <= 110 ? &UI_M : ui_text_w(&UI_B, t) <= 160 ? &UI_B : &UI_S; int w = ui_text_w(f, t);
    if (k && k[0]) { if (x + w + 12 + ui_text_w(&UI_S, k) <= end) ui_text_right(s, end, NOW_Y + 1, &UI_S, k, UI_WHITE, SMALL); else w = end - x; }
    else { const int from = beat_knobs(s, end, end - x - w - 10, v); if (from - x - 10 < w) { w = from - x - 10; f = &UI_S; } }      /* two long names: small, and still apart from the knob */
    ui_text_fit(s, x, NOW_Y - (f == &UI_M ? 2 : f == &UI_B ? 0 : -1), w, f, t, c, SMALL);
}
/* Any thread that owns px, W x H */
void fx_all_page(const struct fx_show *v, uint16_t *px)
{
    const ui_surface s = { px, W, H }; struct fx_bank b[FXB_MAX]; const int n = fxd_banks(v, b), at = v->bank < n ? v->bank : 0;
    ui_fill(&s, 0, 0, W, H, UI_BLACK); ui_fill(&s, 0, 0, W, 1, UI_CYAN);
    const int plus = (b[at].grid ? grid : alone)(&s, v, b, n, at);
    now_color(&s, v); now_beat(&s, v); fxd_foot(&s, v, plus);
}
