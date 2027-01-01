/* fx_full.c -- ExtendRR: the FX page over the whole screen (fx_page_size = full screen): its rows, and how it looks.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Left all effects in groups, the player's own first. Right what sounds now, where and how strong, what each control on the unit does
 * at this moment, and what the effect under the cursor is. Below all decks, because the page covers their screen. fx_play.c moves the
 * cursor through the rows of fx_full_rows and does what PUSH says. The tile that sounds is green and says ON, and nothing else on the page
 * is green: slate, white and grey as the player's own screens. A white frame is the cursor, a white line under a tile what is set.
 */
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "../../ask/deckcol.h"
#include "fx_draw.h"
#include "../../ask/busy.h"

#define LEFT    12
#define LEFT_W  496
#define TOP     42
#define ROOM    368                                  /* for the rows, down to the hints */
#define HEAD_H  17
#define PANE_X  528
#define PANE_W  260
#define HINT_Y  420
#define DECK_Y  440
#define DECK_H  40
#define SLATE   FXD_SLATE
#define REST    FXD_REST
#define FRAME   FXD_FRAME
#define NAVY    UI_RGB(32, 58, 134)                  /* the bar of the title */

uint16_t fx_full_px[FM_W * FM_H];
XRR_MAY_LACK(xrr_samples_pads);       /* samples.h */

int fx_full_rows(struct fx_full_row *r, int more, int chains)
{
    static const struct { struct fx_full_row r; uint8_t is; } ALL[FX_FULL_ROWS] = {
        { { "BEAT FX: STOCK", 4, { 0, 1, 2, 3 } }, 0 }, { { NULL, 4, { 6, 8, 11, 4 } }, 0 },
        { { "BEAT FX: " XRR_PRODUCT, 4, { FXT_REV_ROLL, 7, 10, 5 } }, 0 },
        { { "BEAT FX: 7 MORE", 4, { 12, 13, FXT_RISER, 14 } }, 1 }, { { NULL, 3, { 15, 16, 17 } }, 1 },
        { { "PAIRS: TWO IN A ROW", 4, { FXT_N, FXT_N + 1, FXT_N + 2, FXT_N + 3 } }, 2 }, { { NULL, 2, { FXT_N + 4, FXT_N + 5 } }, 2 },
        { { "COLOR FX", 4, { FXT_COLOR, FXT_COLOR + 1, FXT_COLOR + 2, FXT_COLOR + 3 } }, 0 },
        { { "SHIFT + FX ON/OFF ENDS IT WITH", 4, { FXT_WAY, FXT_WAY + 1, FXT_WAY + 2, FXT_OFF } }, 0 },
        { { "BEAT < >", FXT_SETS, { FXT_SET, FXT_SET + 1, FXT_SET + 2, FXT_SET + 3, FXT_SET + 4, FXT_SET + 5 } }, 0 } };
    int n = 0;
    for (int i = 0; i < FX_FULL_ROWS; i++) if ((ALL[i].is != 1 || more) && (ALL[i].is != 2 || chains)) r[n++] = ALL[i].r;
    return n;
}

/* what each is, in few words; '|' = the next line */
static const char *const WHAT[FXT_N] = {
    "One repeat of the sound", "Repeats that fade out", "An echo that changes the pitch", "The echo of a large room", "The song higher or lower:|BEAT < > sets how far", "Rough sound of an old sampler",
    "Cuts the song on and off|to the beat", "Chops the song in patterns:|BEAT < > or the row below", "Repeats a short piece|again and again", "A short piece backwards,|again and again", "Opens and closes the sound|to the beat", "A slow sweep, like a jet",
    "A very large room", "Rising noise, falling bass", "Softer and louder to the beat", "A deep, slow sweep", "The song sounds like vowels", "Like a telephone", "Noise with reverb over the song|BEAT < >: tremolo",
};
static const char *cell_name(const struct fx_show *v, int i, char *o, size_t cap)
{
    if (i < FXT_N) return FX_TILE[i].name;
    if (i < FXT_WAY) {
        struct fx_parts q = fx_parts(i, -1);
        if (i == FXT_N + FX_OWN) return "YOUR OWN";
        fx_chain_name(o, cap, q.tile[0], q.tile[1]); return o;
    }
    if (i < FXT_SET) return FX_WAY_NAME[i - FXT_WAY];
    if (i < FXT_COLOR) { return i - FXT_SET < v->rows ? FX_LIST[(int)v->row].pick[i - FXT_SET] : ""; }
    return i < FXT_OFF ? v->cname[i - FXT_COLOR] : "ALL OFF";
}
static int any(const struct fx_show *v) { return v->on || v->cfx; }
static int goes_with(const struct fx_show *v, int i)       /* it can be added to what is on */
{
    return v->on && !v->step && !v->why && (i < FXT_N ? !fxd_lit(v, i) && fxd_join(v, i).gone < 0 : i >= FXT_COLOR && i < FXT_OFF && !v->cfx);
}
static void tile(const ui_surface *s, const struct fx_show *v, int i, int x, int y, int w, int h)
{
    char n[24]; const char *t = cell_name(v, i, n, sizeof n); int cursor = i == v->cur, set = 0, on = 0, can = 1;
    if (i < FXT_WAY) {
        set = fxd_set(v, i); on = set && v->on && i < FXT_N;      /* a pair: its two are the green ones */
        can = i < FXT_N ? !v->why || (v->why < FXS_NO_TYPES && FX_TILE[i].stock) : !v->why && v->chains > 0;
        if (v->step) { can = i < FXT_N && fx_chain_can(v->step == 1 ? i : v->first, v->step == 1 ? -1 : i); set = v->step == 2 && i == v->first; on = 0; }
    } else if (i < FXT_SET) { set = i - FXT_WAY == v->way; on = v->ends == i - FXT_WAY + 1; can = !v->why && !v->step; }
    else if (i < FXT_COLOR) set = i - FXT_SET == v->row_at;
    else if (i < FXT_OFF) { on = v->cfx == i - FXT_COLOR + 1; can = !v->step; }
    else can = any(v);
    uint16_t bg = on ? UI_GREEN : cursor ? SLATE : REST; int plus = goes_with(v, i); const ui_font *f = ui_text_w(&UI_B, t) > w - (plus ? 34 : 8) ? &UI_S : &UI_B;
    int edge = h < 30 ? 2 : 3;
    ui_block(s, x, y, w, h, cursor ? UI_WHITE : bg, UI_BLACK);
    if (cursor) ui_block(s, x + edge, y + edge, w - 2 * edge, h - 2 * edge, bg, UI_WHITE);
    int two = on && h >= 34, ty = y + (h - f->cap) / 2 - (two ? 7 : 0);
    if (two) ui_text(s, x + (w - ui_text_w(&UI_S, "ON")) / 2, ty + f->cap + 5, &UI_S, "ON", UI_BLACK, bg);
    int tw = ui_text_w(f, t), aside = plus && tw > w - 34 ? 12 : 0;
    ui_text(s, x + (w - aside - tw) / 2, ty, f, t, on ? UI_BLACK : can ? UI_WHITE : UI_DIM, bg);
    if (set && !on) ui_fill(s, x + 12, y + h - (h < 30 ? 2 : cursor ? 6 : 4), w - 24, 2, UI_WHITE);
    if (i < FXT_N && FX_TILE[i].stock) fxd_mark(s, x + 6, y + 6, on ? UI_BLACK : FRAME);
    if (plus) ui_text(s, x + w - 14, h < 30 ? y + (h - UI_S.cap) / 2 : y + 4, &UI_S, "+", UI_WHITE, bg);
}
static void left(const ui_surface *s, const struct fx_show *v)
{
    struct fx_full_row r[FX_FULL_ROWS]; int n = fx_full_rows(r, v->more, v->chains), heads = 0, y = TOP, step; char t[64];
    for (int i = 0; i < n; i++) heads += r[i].head != NULL;
    step = (ROOM - heads * HEAD_H) / n; if (step > 44) step = 44;
    ui_fill(s, 0, TOP - 2, PANE_X - 8, HINT_Y - TOP - 2, UI_BLACK);
    for (int i = 0; i < n; i++, y += step) {
        int c = r[i].n, w;
        if (r[i].cell[0] == FXT_SET) { if (!v->rows || v->step) break; c = v->rows; }
        if (r[i].head) {
            snprintf(t, sizeof t, "%s", r[i].head);
            if (r[i].cell[0] == FXT_COLOR) { if (v->cbank) snprintf(t, sizeof t, "COLOR FX: BANK %d", v->cbank); else snprintf(t, sizeof t, "COLOR FX: STOCK"); }
            if (r[i].cell[0] == FXT_SET) snprintf(t, sizeof t, fxd_def(v) == &FX_LIST[(int)v->row] ? "BEAT < > ON %s" : "%s: pattern, set with the knob", FX_LIST[(int)v->row].name);
            ui_text(s, LEFT, y + 1, &UI_S, t, FRAME, UI_BLACK);
            const char *key = r[i].cell[0] == 0 ? v->on ? "+ can be added" : "one or two at a time" : r[i].cell[0] == FXT_REV_ROLL ? v->on ? "+ can be added" : "one can be added" : r[i].cell[0] == FXT_COLOR ? "one can be added" : NULL;
            if (key) ui_text_right(s, LEFT + LEFT_W, y + 1, &UI_S, key, FRAME, UI_BLACK);
            y += HEAD_H;
        }
        w = (LEFT_W + 4) / (c > 4 ? c : 4) - 4;
        for (int k = 0; k < c; k++) tile(s, v, r[i].cell[k], LEFT + k * (w + 4), y, w, step - 4);
    }
}

static const char *channel(const struct fx_show *v)
{
    return v->ch == FXC_DECK1 ? "DECK 1" : v->ch == FXC_DECK2 ? "DECK 2" : v->ch == FXC_MIC ? "MIC" : v->ch == FXC_AUX ? "AUX" : v->ch == FXC_MASTER ? "MASTER" : "no channel";
}
static void title(const ui_surface *s, const struct fx_show *v)
{
    char t[96], n[72]; const char *ch = channel(v); int many = fxd_count(v); fxd_names(v, n, sizeof n);
    if (many > 1) snprintf(t, sizeof t, "%d ON: %s", many, n);
    else if (v->on) snprintf(t, sizeof t, "ON: %s, %s, %d %%", n, ch, v->level);
    else if (v->cfx) snprintf(t, sizeof t, "ON: COLOR FX %s, DECK 1 and 2", v->color);
    else snprintf(t, sizeof t, "Nothing is on");
    ui_fill(s, 0, 0, FM_W, TOP - 6, NAVY); ui_fill(s, 0, TOP - 6, FM_W, 4, UI_BLACK);
    ui_text(s, LEFT, 10, &UI_M, "EFFECTS", UI_WHITE, NAVY); ui_text_right(s, FM_W - LEFT, 10, &UI_M, t, UI_WHITE, NAVY);
}
static void says(const ui_surface *s, int y, const char *key, const char *what, uint16_t c)
{
    ui_text(s, PANE_X, y, &UI_S, key, FRAME, UI_BLACK);
    int from = PANE_X + (ui_text_w(&UI_S, key) > 100 ? ui_text_w(&UI_S, key) + 8 : 108);
    ui_text_fit(s, from, y, PANE_X + PANE_W - from, &UI_S, what, c, UI_BLACK);
}
/* right: what the controls on the unit do now, then what stands under the cursor */
static void pane(const ui_surface *s, const struct fx_show *v)
{
    const struct fx_def *f = fxd_def(v); char t[64], k[40]; const char *b = fxd_beat(v); int y = TOP, i = v->cur, pair = fxd_chain(v), many = fxd_count(v) - (v->cfx && !v->cmine);
    ui_fill(s, PANE_X - 8, TOP - 2, FM_W - PANE_X + 8, HINT_Y - TOP - 2, UI_BLACK); ui_fill(s, PANE_X - 10, TOP, 1, ROOM, FRAME);
    ui_text(s, PANE_X, y + 1, &UI_S, "THE CONTROLS NOW", FRAME, UI_BLACK); y += HEAD_H + 4;
    fxd_dial(s, PANE_X + 24, y + 23, v->level, UI_WHITE);
    { struct fx_show o = *v; o.on = 1; o.color[0] = 0; fxd_names(&o, k, sizeof k); }      /* on or not: what LEVEL/DEPTH is for */
    ui_text_fit(s, PANE_X + 58, y + 4, PANE_W - 58, ui_text_w(&UI_M, k) > PANE_W - 58 ? &UI_B : &UI_M, v->tile >= 0 ? k : "No effect chosen", UI_WHITE, UI_BLACK);
    ui_text_fit(s, PANE_X + 58, y + 30, PANE_W - 58, &UI_S, v->waits ? FXD_WAITS : pair ? "LEVEL/DEPTH: both effects" : "LEVEL/DEPTH: strength", UI_GREY, UI_BLACK); y += 58;
    says(s, y, "CH SELECT", channel(v), UI_WHITE); y += 22;
    if (f && v->picks == 1) b = "has no effect here";
    k[0] = 0;
    if (pair && b && b[0]) { int who = fxd_beat_for(v, k, sizeof k); snprintf(t, sizeof t, "%s: %s", who > 1 ? "both" : FX_SHORT[fxd_tile_at(v, who)], b); b = t; }
    says(s, y, "BEAT < >", b && b[0] ? b : "see the stock screen", b && b[0] ? UI_WHITE : UI_GREY); y += 22;
    if (k[0]) { says(s, y, "", k, UI_WHITE); y += 22; }
    if (v->manual) { snprintf(t, sizeof t, v->hand ? "speed %s" : "PUSH on MANUAL first", fx_speed_name(v->speed, (float)v->bpm_x10 / 10.f)); says(s, y, "TURN", t, UI_WHITE); y += 22; }
    says(s, y, "FX ON/OFF", many > 1 ? "switches all off" : many ? v->cfx && !v->cmine ? "BEAT FX off" : "switches it off" : "switches it on", UI_WHITE); y += 22;
    says(s, y, "with SHIFT", !v->on ? "the same" : FX_WAY_NAME[v->way], v->on ? UI_WHITE : UI_GREY); y += 22;
    if (v->cfx) snprintf(t, sizeof t, "%s", v->color); else snprintf(t, sizeof t, "no COLOR FX is on");
    says(s, y, "COLOR knobs", t, v->cfx ? UI_WHITE : UI_GREY); y += 24;
    if (y > TOP + 240) ;                              /* no room for a picture */
    else if (fxd_gate(v) >= 0) fxd_steps(s, PANE_X, y, PANE_W, 14, v, fxd_gate(v), v->on ? UI_WHITE : UI_GREY);
    else if (f == &FX_LIST[FXL_NOISE_UP]) { ui_fill(s, PANE_X, y + 4, PANE_W, 6, UI_LINE); ui_fill(s, PANE_X, y + 4, PANE_W * (v->on ? v->far : 0) / 100, 6, UI_WHITE); }
    y = TOP + 258; ui_fill(s, PANE_X, y, PANE_W, 1, FRAME); y += 10;
    const char *head = cell_name(v, i, k, sizeof k), *is = "", *what = "";
    if (i < FXT_N) { is = FX_TILE[i].stock ? "STOCK" : XRR_PRODUCT; what = WHAT[i]; }
    else if (i < FXT_WAY) { is = XRR_PRODUCT; what = i == FXT_N + FX_OWN ? "Two effects of your choice.|SHIFT + PUSH: choose again" : "The first feeds the second.|LEVEL/DEPTH controls both"; }
    else if (i < FXT_SET) what = i == FXT_WAY + FXW_CUT ? "The effect ends at once" : i == FXT_WAY + FXW_ECHO ? "Hold: the song fades out in an|echo. Let go: the song is back" : "The song spins back, then|continues in time. Hold: it waits";
    else if (i < FXT_COLOR) what = "The pattern that BEAT < > sets";
    else if (i < FXT_OFF) { is = v->cbank ? XRR_PRODUCT : "STOCK"; what = "The COLOR knob of each channel|controls it. In the centre: off"; }
    else what = "BEAT FX and COLOR FX off";
    ui_text_fit(s, PANE_X, y, PANE_W - 60, &UI_B, head, UI_WHITE, UI_BLACK); ui_text_right(s, PANE_X + PANE_W, y, &UI_S, is, UI_GREY, UI_BLACK); y += 24;
    const char *z = strchr(what, '|');
    snprintf(t, sizeof t, "%.*s", z ? (int)(z - what) : 60, what); ui_text_fit(s, PANE_X, y, PANE_W, &UI_S, t, UI_GREY, UI_BLACK);
    if (z) ui_text_fit(s, PANE_X, y + 20, PANE_W, &UI_S, z + 1, UI_GREY, UI_BLACK);
    if (fxd_chain(v) && i == v->tile) { fxd_beat_for(v, t, sizeof t); ui_text_fit(s, PANE_X, y + 40, PANE_W, &UI_S, t, UI_GREY, UI_BLACK); }
}
static void hints(const ui_surface *s, const struct fx_show *v)
{
    int x = LEFT, y = HINT_Y, i = v->cur, lit = (i < FXT_WAY && fxd_lit(v, i)) || (i >= FXT_COLOR && i < FXT_OFF && v->cfx == i - FXT_COLOR + 1); char t[64], k[32];
    const char *push = i == FXT_OFF ? any(v) ? "all off" : "nothing is on" : i >= FXT_SET && i < FXT_COLOR ? "set it" : i >= FXT_WAY && i < FXT_SET ? "end the effect this way" : lit ? "switch it off" : i < FXT_WAY ? fxd_push(v, i, k, sizeof k) : v->cfx ? "in place of the other COLOR FX" : v->on ? "add it" : "switch it on";
    static const char *const SAYS[] = { NULL, "Not enough memory for the " XRR_PRODUCT " effects. The stock effects work.", "The " XRR_PRODUCT " effects are switched off (beatx = off). The stock effects work.",
        "Beat FX types are switched off (rrfx = off): only COLOR FX here.", "Beat FX is set to STOCK: MENU > Beat FX, any effect." };
    ui_fill(s, 0, y - 6, FM_W, DECK_Y - y + 5, UI_BLACK);
    if (v->why) { ui_text(s, x, y, &UI_S, SAYS[v->why], UI_WHITE, UI_BLACK); ui_text_right(s, FM_W - LEFT, y, &UI_S, "BACK: back", UI_GREY, UI_BLACK); return; }
    if (v->said[0]) { ui_fill(s, 0, y - 6, FM_W, DECK_Y - y + 5, SLATE); ui_text_fit(s, x, y, FM_W - 2 * LEFT, &UI_S, v->said, UI_WHITE, SLATE); return; }
    if (v->manual && v->hand) { ui_text(s, x, y, &UI_S, "TURN: how fast   PUSH: choose effects again", UI_WHITE, UI_BLACK); return; }
    if (v->step) {
        if (v->step == 1) snprintf(t, sizeof t, "YOUR OWN, 1 of 2: which effect is first?"); else snprintf(t, sizeof t, "YOUR OWN, 2 of 2: which effect follows %s?", FX_SHORT[v->first]);
        x = ui_text(s, x, y, &UI_S, t, UI_WHITE, UI_BLACK) + 2 * UI_GAP; x = ui_hint(s, x, y, UI_I_PUSH, NULL, v->step == 1 ? "set as first" : "set and play", UI_WHITE) + 2 * UI_GAP;
        ui_hint(s, x, y, UI_I_N, "BACK", "back", UI_GREY); return;
    }
    if (i == FXT_N + FX_OWN && v->own < 0) push = "choose two effects";
    x = ui_hint(s, x, y, UI_I_TURN, NULL, "choose", UI_GREY) + 2 * UI_GAP; x = ui_hint(s, x, y, UI_I_N, "SHIFT + TURN", "rows", UI_GREY) + 2 * UI_GAP;
    ui_hint(s, x, y, UI_I_PUSH, NULL, push, UI_WHITE);
    if (v->track[0]) snprintf(t, sizeof t, "%s   BACK: back", v->track); else snprintf(t, sizeof t, "BACK: back");
    ui_text_right(s, FM_W - LEFT, y, &UI_S, t, UI_GREY, UI_BLACK);
}
static void deck(const ui_surface *s, int d, const fm_deck *k)      /* as under the menu. The one that plays is lighter; its time runs out: black on white */
{
    int x = d * (FM_W / 2), mid = DECK_Y + DECK_H / 2, end = x + FM_W / 2 - 14, at = x + 14; char n[2] = { (char)('1' + d), 0 }; uint16_t ink, c = xrr_deck_tile(d, k->playing ? TILE_PLAYS : TILE_USE, &ink);
    ui_fill(s, x, DECK_Y, FM_W / 2, DECK_H, UI_BLACK); ui_fill(s, x, DECK_Y, FM_W / 2, 1, FRAME);
    ui_fill(s, at, mid - 12, UI_DECK_W, 24, c); ui_text(s, at + (UI_DECK_W - ui_text_w(&UI_B, n)) / 2, mid - UI_B.cap / 2, &UI_B, n, ink, c); at += UI_DECK_W + 10;
    if (k->loaded && k->left[0]) {
        if (k->soon) ui_fill(s, end - ui_text_w(&UI_M, k->left) - 6, mid - 14, ui_text_w(&UI_M, k->left) + 12, 28, UI_WHITE);
        end = ui_text_right(s, end, mid - UI_M.cap / 2, &UI_M, k->left, k->soon ? UI_BLACK : k->playing ? UI_WHITE : UI_GREY, k->soon ? UI_WHITE : UI_BLACK) - 12;
    }
    if (k->loaded && k->bpm[0]) end = ui_text_right(s, end, mid + UI_M.cap / 2 - UI_R.cap, &UI_R, k->bpm, UI_GREY, UI_BLACK) - 10;
    ui_text_fit(s, at, mid - UI_R.cap / 2, end - at, k->msg[0] ? &UI_B : &UI_R, k->msg[0] ? k->msg : k->loaded ? k->title : "No song", k->msg[0] || k->playing ? UI_WHITE : UI_GREY, UI_BLACK);
}
/* The menu's thread, before every copy: only what is not as in the picture. A turn of LEVEL/DEPTH is the title and the right side */
void fx_full_page(void)
{
    static struct fx_show was; static fm_deck had[FM_DECKS]; static int drawn, decks;
    const ui_surface s = { fx_full_px, FM_W, FM_H }; struct fx_show v, a, b; fm_deck k[FM_DECKS]; int n;
    fxd_now(&v);
    a = v; b = was;
    a.level = b.level = a.far = b.far = a.speed = b.speed = 0; a.ch = b.ch = 0; a.bpm_x10 = b.bpm_x10 = 0; memset(a.value, 0, sizeof a.value); memset(b.value, 0, sizeof b.value);
    if (!drawn || memcmp(&a, &b, sizeof a)) { left(&s, &v); hints(&s, &v); }
    if (!drawn || memcmp(&v, &was, sizeof v)) { title(&s, &v); pane(&s, &v); }
    memcpy(k, had, sizeof k); n = deckline_all(k, xrr_now_ms());
    for (int d = 0; d < 2; d++) if (!k[d].msg[0] && xrr_samples_pads && xrr_samples_pads(d)) snprintf(k[d].msg, sizeof k[d].msg, "The pads play SAMPLES");      /* its own sign has no room here */
    for (int d = 0; v.hide && d < n; d++) k[d].bpm[0] = 0;              /* beatmatch practice by ear */
    for (int d = 0; d < n; d++) if (!drawn || decks != n || memcmp(&k[d], &had[d], sizeof k[d])) {
        if (n == 2) deck(&s, d, &k[d]); else { deck_col(&s, n, d, DECK_Y + 1, DECK_H - 1, &k[d], 1); ui_fill(&s, 0, DECK_Y, FM_W, 1, FRAME); }
    }
    was = v; memcpy(had, k, sizeof had); drawn = 1; decks = n;
}
