/* ctc_draw.c -- ExtendRR: CATCH on the screen: a pad's field in the sampler's panel, and the sign while a loop sounds. See ctc_int.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * An empty pad says what it would catch. A loop is its picture, how long it is and what it does: READY in amber as long as nobody has heard it,
 * green while it sounds, an amber frame while it waits for the beat. The line in it moves on with each beat. NO LOWS: a deck has the bass now.
 * All on the menu's thread. A loop it draws from is kept for a second after it was taken off (catch.c), and this takes a millisecond.
 */
#define CTC_HOME
#include "../../core/xrr.h"
#include "../../ui/dock.h"
#include "catch.h"
#include "ctc_int.h"

#define WAVE  UI_RGB(120, 132, 150)

static void bars(char *t, unsigned n, int b) { snprintf(t, n, b == 1 ? "%d BAR" : "%d BARS", b); }
static void picture(const ui_surface *s, int x, int y, int w, int h, const struct ctc_loop *l, uint16_t c)
{
    for (int i = 0; i < w; i++) {
        int k = l->shape[i * CTC_COLS / w] * (h / 2) / 255; if (k < 1) k = 1;
        ui_fill(s, x + i, y + h / 2 - k, 1, 2 * k, c);
    }
}
/* 1 2 4 8, the one that counts light */
static void lengths(const ui_surface *s, int x, int y, uint16_t bg, uint16_t c)
{
    for (int b = 1; b <= 8; b *= 2) {
        char t[2] = { (char)('0' + b), 0 }; int is = b == ctc_len();
        if (is) ui_fill(s, x - 5, y - 4, ui_text_w(&UI_B, t) + 10, UI_B.cap + 8, UI_SELECT);
        x = ui_text(s, x, y, &UI_B, t, is ? UI_BLACK : c, is ? UI_SELECT : bg) + 11;
    }
}
int ctc_field(const ui_surface *s, int x, int y, int w, int h, int p, int mine)
{
    const struct ctc_loop *l; int is = ctc_pad(p, &l), beat = 0, st = ctc_sound_is(p, &beat), right = x + w - 8, held = ctc_held() == p; char no[2] = { (char)('1' + p), 0 }, t[24];
    if (is == CTC_P_NOT) return 0;
    int on = st == CTC_SOUNDS || st == CTC_GOES, waits = st == CTC_COMES || st == CTC_GOES || is == CTC_P_WORKS;
    uint16_t bg = on ? UI_GREEN : mine && l ? DOCK_REST : UI_BLACK, text = on ? UI_BLACK : mine ? UI_WHITE : UI_GREY, low = on ? UI_BLACK : mine ? UI_GREY : UI_DIM;
    dock_pad(s, x, y, h, bg, waits ? UI_AMBER : 0);
    ui_text(s, x + 8, y + 8, &UI_B, no, low, bg);
    x += 8;
    if (!l) {
        const char *why = ctc_pad_says(p), *what = is == CTC_P_WORKS ? "CATCHING" : why ? "NOTHING CAUGHT" : "CATCH"; const ui_font *f = is == CTC_P_WORKS || why ? &UI_B : &UI_M;
        dock_words(s, x, y + 32, right - x, 18, 2, f, what, mine ? UI_WHITE : UI_DIM, bg);
        if (held && !why) { lengths(s, x + 3, y + h - 20, bg, UI_GREY); return 1; }
        char say[40]; snprintf(say, sizeof say, ctc_bars() == 1 ? "the last bar" : "the last %d bars", ctc_bars());
        const char *low_ = is == CTC_P_WORKS ? "until this bar ends" : why ? why : ctc_undo(p) ? "SHIFT + pad: undo" : say;
        dock_words(s, x, y + h - 32, right - x, 15, 2, why ? &UI_B : &UI_S, low_, why ? UI_AMBER : low, bg);
        return 1;
    }
    picture(s, x, y + 27, right - x, 26, l, on ? UI_BLACK : mine ? WAVE : UI_DIM);
    if (on) { int all = 4 * l->bars, a = x + (right - x) * (beat % all) / all, b = x + (right - x) * (beat % all + 1) / all; ui_fill(s, a, y + 23, b - a > 3 ? b - a - 1 : 2, 3, UI_BLACK); ui_fill(s, a, y + 25, 2, 30, UI_WHITE); }
    bars(t, sizeof t, l->bars); ui_text_right(s, right, y + 8, &UI_S, t, text, bg);
    if (on && ctc_room_cut()) ui_text(s, x, y + 63, &UI_S, "NO LOWS", text, bg);
    if (held) { lengths(s, x + 3, y + h - 20, bg, low); return 1; }
    ui_text(s, x, y + h - 20, &UI_B, st == CTC_COMES ? "WAITS" : st == CTC_GOES ? "ENDS" : on ? "ON" : ctc_fresh(p) ? "READY" : "OFF", on ? UI_BLACK : ctc_fresh(p) || waits ? UI_AMBER : low, bg);
    return 1;
}
int ctc_cell(int p, char *name, unsigned n)
{
    const struct ctc_loop *l; int is = ctc_pad(p, &l), st = ctc_sound_is(p, NULL);
    if (is == CTC_P_NOT) return 0;
    if (l) snprintf(name, n, "loop"); else snprintf(name, n, "%s", is == CTC_P_WORKS ? "catching" : "catch");
    return !l ? is == CTC_P_WORKS ? 3 : 1 : st == CTC_SOUNDS ? 2 : st == CTC_SILENT ? 1 : 3;
}
int ctc_lit(int p, long ms)
{
    const struct ctc_loop *l; int is = ctc_pad(p, &l), st = ctc_sound_is(p, NULL);
    if (is == CTC_P_NOT || (is == CTC_P_FREE && !ctc_page())) return -1;
    if (is == CTC_P_FREE) return 0;                          /* the sound of the other page is not on this pad */
    return is == CTC_P_WORKS || st == CTC_COMES || st == CTC_GOES ? ms / 200 % 2 : st == CTC_SOUNDS ? ms / 80 % 2 : 1;
}
int ctc_plays(int p) { const struct ctc_loop *l; return ctc_pad(p, &l) == CTC_P_LOOP && ctc_sound_is(p, NULL) == CTC_SOUNDS; }
const char *ctc_foot(int wide)
{
    int some = 0, sounds = 0;                                /* sounds from the stick: then the panel's own hint about them stays */
    if (!ctc_on()) return NULL;
    for (int p = 0; p < CTC_PADS; p++) { int is = ctc_pad(p, NULL); some |= is == CTC_P_LOOP; sounds |= is == CTC_P_NOT; }
    if (ctc_held() >= 0) return "BEAT < >: length";
    return ctc_sounding(0) | ctc_sounding(1) ? wide ? "SHIFT + HOT CUE: stop loops" : "SHIFT + HOT CUE: stop" : some ? "SHIFT + pad: empty the pad" : sounds ? NULL : "Press a pad: catch a loop";
}
unsigned ctc_look(void)
{
    unsigned h = (unsigned)((ctc_bars() + 16 * ctc_len()) * 16 + ctc_held() + 1) + (unsigned)(ctc_on() + 2 * ctc_page()) * 1024u;
    for (int p = 0; p < CTC_PADS; p++) {
        const struct ctc_loop *l; int beat = 0, is = ctc_pad(p, &l), st = ctc_sound_is(p, &beat);
        h = h * 31u + (unsigned)(is + 4 * st + 16 * beat + 1024 * ctc_fresh(p) + 2048 * ctc_undo(p) + 4096 * (ctc_pad_says(p) != NULL) + 8192 * ctc_room_cut()) + (unsigned)(uintptr_t)l;
    }
    return h;
}
void ctc_sign(const ui_surface *s, int x, int y, int w, int h, int decks)
{
    int t = y + (h - UI_S.cap) / 2, at = x + 8;
    ui_fill(s, x, y, w, h, UI_BLACK);
    at = ui_text(s, at, t, &UI_S, "LOOP", UI_GREEN, UI_BLACK) + 8;
    for (int p = 0; p < CTC_PADS; p++) if (decks >> (p / 4) & 1 && ctc_sounding(p / 4) >> (p % 4) & 1) {
        char no[2] = { (char)('1' + p), 0 }; int on = ctc_sound_is(p, NULL) == CTC_SOUNDS, cw = ui_text_w(&UI_S, no) + 8;
        if (on) ui_fill(s, at - 4, t - 3, cw, UI_S.cap + 6, UI_GREEN); else ui_outline(s, at - 4, t - 3, cw, UI_S.cap + 6, 1, UI_AMBER);
        ui_text(s, at, t, &UI_S, no, on ? UI_BLACK : UI_WHITE, on ? UI_GREEN : UI_BLACK);
        at += cw + 3;
    }
    if (x + w - 8 - ui_text_w(&UI_S, "SHIFT + HOT CUE: stop") > at + 6) ui_text_right(s, x + w - 8, t, &UI_S, "SHIFT + HOT CUE: stop", UI_GREY, UI_BLACK);
    else if (x + w - 8 - ui_text_w(&UI_S, "SHIFT + HOT CUE") > at) ui_text_right(s, x + w - 8, t, &UI_S, "SHIFT + HOT CUE", UI_GREY, UI_BLACK);
}
