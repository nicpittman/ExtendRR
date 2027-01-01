/* browser_original.c -- ExtendRR: the MODS browser's drawing, the first look.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The drawing of d18 to d42, moved here unchanged but for the title SONGS, deck 2 in pink as in the views, two dots
 * at the end of a cut text and room beside the deck marks (tests/look_test.c compares its pixels), and the
 * lists BEST MATCHES and HISTORY in the same style. With INFO on the list ends at BRW_INFO_X, the panel (songinfo.c) beside it.
 */
#include "../../platform/bpm.h"
#include "browser_sort.h"
#include "places.h"
#include "brw_look.h"
#include "taglist.h"
#include "../../ui/deckcolor.h"
#include "../../ask/listen.h"
XRR_MAY_LACK(xrr_listen_row);      /* ask/listen.h */
#include "ui/pixel_font.h"              /* XZ Mods, build/xz (third_party/xz) */

#define RGB565(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
#define C_BG     RGB565(8, 11, 20)
#define C_BAR    RGB565(16, 24, 44)
#define C_EDGE   RGB565(0, 150, 230)
#define C_TITLE  RGB565(255, 255, 255)
#define C_TEXT   RGB565(220, 228, 240)
#define C_DIM    RGB565(110, 120, 140)
#define C_SEL    RGB565(0, 80, 150)
#define C_SOFT   RGB565(160, 176, 200)        /* dim, under the cursor */
#define C_ALT    RGB565(12, 16, 28)
#define C_VAL    RGB565(120, 210, 255)
#define C_ON     RGB565(90, 230, 120)
#define C_STEMMARK RGB565(63, 208, 176)        /* d30 step 10 (d): the stems glyph (teal) */
#define C_WARN   RGB565(255, 205, 60)
#define C_OFF    RGB565(240, 110, 90)
#define C_D1     xrr_deck_color(0)            /* ../../ui/deckcolor.h */
#define C_D2     xrr_deck_color(1)
static const uint16_t MSG_C[] = { [M_HINT] = C_VAL, [M_DONE] = C_ON, [M_WAIT] = C_WARN, [M_FAIL] = C_OFF };

static uint16_t *P; static int PW = BRW_W, PH = BRW_H;
static void rect(int x, int y, int w, int h, uint16_t c)
{
    for (int j = y < 0 ? 0 : y; j < y + h && j < PH; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < PW; i++) P[j * PW + i] = c;
}
static void frame(int x, int y, int w, int h, int t, uint16_t c) { rect(x, y, w, t, c); rect(x, y + h - t, w, t, c); rect(x, y, t, h, c); rect(x + w - t, y, t, h, c); }
/* at most max characters; a longer text ends in two dots: one looks like a part of the name */
static int text(int x, int y, const char *t, int max, uint16_t c)
{
    int n = (int)strlen(t);
    for (int i = 0; i < n && i < max; i++, x += 12) {
        unsigned ch = (unsigned char)t[i];
        if (n > max && i >= max - 2) ch = '.';
        for (unsigned r = 0; r < 7; r++) {
            uint8_t bits = xz_pixel_font_row(ch, r);
            for (int k = 0; k < 5; k++) if (bits & (16 >> k)) rect(x + k * 2, y + (int)r * 2, 2, 2, c);
        }
    }
    return x;
}
static int tw(const char *t, int max) { int n = (int)strlen(t); if (n > max) n = max; return n ? n * 12 - 2 : 0; }

int brw_toast_w_original(const char *t) { return tw(t, 24) + 16; }
void brw_toast_original(uint16_t *px, int w, const char *t, int kind)
{
    P = px; PW = w; PH = BRW_TOAST_H;
    rect(0, 0, w, BRW_TOAST_H, C_BAR); rect(0, BRW_TOAST_H - 2, w, 2, C_EDGE); rect(0, 0, 2, BRW_TOAST_H, C_EDGE);
    text((w - tw(t, 24)) / 2, 8, t, 24, MSG_C[kind]);
    PW = BRW_W; PH = BRW_H;
}

/* BEST MATCHES: what it is for in the title bar, left of x1; deck block, key and BPM as large as the rest */
static void mix_title(const brw_now *b, int x1)
{
    const brw_mix *m = b->mix;
    char t[24];
    if (m->deck < 0) { text(8, 8, "BEST MATCHES", 12, C_TITLE); return; }
    int x = text(8, 8, m->song ? "SONGS THAT FIT" : "MATCHES DECK", 14, C_DIM) + 6;
    if (!m->song) { rect(x, 5, 16, 20, m->deck ? C_D2 : C_D1); text(x + 3, 8, m->deck ? "2" : "1", 1, C_BG); x += 26; }
    x = text(x, 8, m->keyt[0] ? m->keyt : "KEY ?", 5, m->keyt[0] ? C_ON : C_WARN) + 12;
    brw_mix_bpm(m->bpm, t, sizeof t);
    x = text(x, 8, m->bpm ? t : "BPM ?", 6, m->bpm ? C_TITLE : C_WARN) + 12;
    const int push = m->other ? 214 + 12 : 0;    /* what PUSH does comes before the notes; only a message hides it, for a moment */
    if (!m->plays && x + 130 + push <= x1) x = text(x, 8, "NOT PLAYING", 11, C_WARN) + 12;
    if (m->mtoff && x + 190 + push <= x1) x = text(x, 8, "MASTER TEMPO OFF", 16, C_WARN) + 12;
    else if (m->mtoff && x + 70 + push <= x1) x = text(x, 8, "MT OFF", 6, C_WARN) + 12;
    if (m->other && x + 214 <= x1) text(x, 8, m->other == 1 ? "PUSH: match deck 1" : m->other == 2 ? "PUSH: match deck 2" : m->other == 3 ? "PUSH: match deck 3" : "PUSH: match deck 4", 18, C_DIM);
}
#define MX_ARTIST 296                            /* its columns; _R: where they end */
#define MX_KEY    440
#define MX_FIT    500
#define MX_BPM_R  706
#define MX_TEMPO_R 790
#define HX_BPM_R  636                            /* HISTORY: room for hours at the end; and for a month */
#define HX_KEY    652
#define SX_BPM_R  424                            /* beside the info panel; _M_: BEST MATCHES */
#define SX_KEY    440
#define SX_LAST_R 490
#define SX_M_KEY  288
#define SX_M_FIT  342
/* how it fits, in at most 11 characters: the key's relation, then what else there is to know */
static void mix_row(const brw_now *b, int i, int ty, int used)
{
    static const char *const LONG[MIX_RELS] = { "SAME", "RELATIVE", "UP 1", "DOWN 1", "BOOST", "KEY ?" };
    static const uint16_t C[MIX_RELS] = { C_ON, C_ON, C_VAL, C_VAL, C_WARN, C_DIM };
    const struct item *it = &b->it[i];
    const mix_fit *f = &b->mix->fit[it->cnt];
    const char *more = f->off > 0 ? "SHARP" : f->off < 0 ? "FLAT" : f->beat == MIX_HALF ? "HALF" : f->beat == MIX_DOUBLE ? "DBL" : NULL;
    char t[16];
    if (b->info) more = NULL;                    /* the panel says it, and the artist and the BPM */
    else text(MX_ARTIST, ty, b->text + it->artist, 11, used ? C_DIM : i == b->v->cur ? C_TEXT : C_VAL);
    text(b->info ? SX_M_KEY : MX_KEY, ty, it->keyt, 4, used ? C_DIM : C_ON);
    int x = text(b->info ? SX_M_FIT : MX_FIT, ty, (more || b->info) && f->rel == MIX_RELATIVE ? "REL" : LONG[f->rel], 8, used ? C_DIM : i == b->v->cur ? C_TITLE : C[f->rel]);
    if (more) text(x + 8, ty, more, 5, used ? C_DIM : C_WARN);
    if (!b->info) { brw_mix_bpm(it->bpm_x100, t, sizeof t); text(MX_BPM_R - tw(t, 6), ty, t, 6, used ? C_DIM : C_TEXT); }
    brw_mix_tempo(f, t, sizeof t); if (!f->nobpm) strcat(t, "%");
    text((b->info ? SX_LAST_R : MX_TEMPO_R) - tw(t, 6), ty, t, 6, used ? C_DIM : C_TITLE);
}

static void draw_list(uint16_t *px, const brw_now *b0, int rows)
{
    const struct brw_place *const v = b0->v;
    const char *const sp = b0->text;
    const int nit = b0->n, right_x = b0->info ? BRW_INFO_X : BRW_W, last_r = b0->info ? SX_LAST_R : 790, mid = b0->cols->mid, last = b0->cols->last, more = b0->hist || last == BY_DATE;
    const int bpm_r = b0->info ? SX_BPM_R : more ? HX_BPM_R : 660, key = b0->info ? SX_KEY : more ? HX_KEY : 676;
    P = px;
    rect(0, 0, BRW_W, BRW_H, C_BG);
    /* title bar: where we are, and a message or the position */
    rect(0, 0, BRW_W, 30, C_BAR); rect(0, 30, BRW_W, 2, C_EDGE);
    char path[200]; int o = 0;
    o += snprintf(path + o, sizeof path - o, "SONGS");
    const int kept = v->lvl == L_TRK && v->cat == C_HIST && v->ctx == HIST_KEPT;      /* IN MEMORY: of no stick */
    if (v->lvl > L_SRC && v->cat < C_N && !kept) o += snprintf(path + o, sizeof path - o, " > USB%d", v->src - 1);
    if (v->lvl > L_CAT && !kept) o += snprintf(path + o, sizeof path - o, " > %s", brw_cat_name(v->cat));
    if (b0->in) o += snprintf(path + o, sizeof path - o, " IN %.27s", b0->in);
    for (int i = 0; v->lvl >= L_LIST && v->cat == C_PLAYLIST && i < v->nfold && o < (int)sizeof path - 1; i++) {
        char crumb[28]; snprintf(crumb, sizeof crumb, "%s", v->crumb[i]);      /* as long as a step of the way was */
        o += snprintf(path + o, sizeof path - o, " > %s", crumb);
    }
    if (v->lvl == L_TRK && v->cat != C_TRACK && v->cat != C_STEMS && (v->cat < C_N || v->cat == C_MY) && o < (int)sizeof path - 1) {
        char ctx[28]; snprintf(ctx, sizeof ctx, "%s", v->ctxname);
        snprintf(path + o, sizeof path - o, " > %s", ctx);
    }
    char right[48];
    uint16_t rc = C_DIM;
    if (b0->msg[0]) { snprintf(right, sizeof right, "%s", b0->msg); rc = MSG_C[b0->msgkind]; }
    else if (nit) snprintf(right, sizeof right, "%d/%d", v->cur + 1, nit);
    else right[0] = 0;
    int rw = tw(right, 30), room = (BRW_W - 24 - rw - 16) / 12;
    const char *pp = path; int pl = (int)strlen(path);
    if (b0->mix) mix_title(b0, BRW_W - 8 - rw - 12);
    else if (pl > room && room > 3) { pp = path + pl - (room - 2); text(8, 8, "..", 2, C_DIM); text(32, 8, pp, room - 2, C_TITLE); }
    else {
        int x = text(8, 8, pp, room, C_TITLE);
        if (b0->up && nit > 1 && !b0->moving) text(x + 24, 8, "SHIFT + TURN: move", 18, C_DIM);
    }
    text(BRW_W - 8 - rw, 8, right, 30, rc);

    /* column header */
    int trk = v->lvl == L_TRK;
    if (b0->info && trk) {
        text(32, 36, "TITLE", 5, C_DIM); text(b0->mix ? SX_M_KEY : SX_KEY, 36, "KEY", 3, C_DIM);
        if (b0->mix) { text(SX_M_FIT, 36, "FIT", 3, C_DIM); text(SX_LAST_R - tw("TEMPO", 5), 36, "TEMPO", 5, C_DIM); }
        else text(SX_BPM_R - tw("BPM", 3), 36, "BPM", 3, C_DIM);
    } else if (b0->mix) {
        text(32, 36, "TITLE", 5, C_DIM); text(MX_ARTIST, 36, "ARTIST", 6, C_DIM); text(MX_KEY, 36, "KEY", 3, C_DIM); text(MX_FIT, 36, "FIT", 3, C_DIM);
        text(MX_BPM_R - tw("BPM", 3), 36, "BPM", 3, C_DIM); text(MX_TEMPO_R - tw("TEMPO", 5), 36, "TEMPO", 5, C_DIM);
    } else if (trk) {
        text(32, 36, "TITLE", 5, C_DIM); text(368, 36, brw_col_name(mid, 0), 7, C_DIM);
        text(bpm_r - tw("BPM", 3), 36, "BPM", 3, C_DIM); text(key, 36, "KEY", 3, C_DIM);
        const char *t = b0->hist ? "SET TIME" : brw_col_name(last, 1); text(790 - tw(t, 8), 36, t, 8, C_DIM);
    } else {
        text(32, 36, v->lvl == L_SRC ? "SOURCE" : v->lvl == L_CAT ? "CATEGORY" : v->cat == C_FIND ? "LAST SEARCHES" : brw_cat_name(v->cat), 14, C_DIM);
        text(last_r - tw("TRACKS", 6), 36, "TRACKS", 6, C_DIM);
    }
    if (b0->left) {                              /* whose the left side's buttons are, while deck 3 is on (ask/dc_sign.h) */
        const char *is = b0->left == 3 ? "LEFT SIDE = DECK 3" : "LEFT SIDE = DECK 1"; char few[16];
        if (trk && b0->mix) { snprintf(few, sizeof few, "LEFT = %s", is + 12); is = few; }
        int w = tw(is, 18) + 8, x = (!trk ? last_r - 82 : b0->mix ? 286 : 354) - w;
        rect(x, 33, w, 18, b0->left == 3 ? C_TITLE : C_DIM); if (b0->left != 3) rect(x + 1, 34, w - 2, 16, C_BG);
        text(x + 4, 35, is, 18, b0->left == 3 ? C_BG : C_TITLE);
    }
    rect(0, 51, BRW_W, 1, C_EDGE);

    if (!nit) {
        const char *e = v->lvl == L_SRC ? "NO LIBRARY: INSERT A STICK WITH A REKORDBOX EXPORT" : "EMPTY";
        char big[32], small[64];
        if (b0->loads) { snprintf(small, sizeof small, "USB%d IS BEING READ. ITS SONGS APPEAR AUTOMATICALLY", b0->loads - 1); text((BRW_W - tw(small, 60)) / 2, 178, small, 60, C_DIM); e = "LOADING SONGS"; }
        if (b0->mix) { brw_mix_empty(b0->mix, big, small); text((BRW_W - tw(small, 60)) / 2, 178, small, 60, C_DIM); e = big; }
        const char *why = brw_hist_empty(v);
        if (why && !b0->hist) text((BRW_W - tw(why, 60)) / 2, 178, why, 60, C_DIM);
        if (b0->hist) { text((BRW_W - tw(HIST_WHEN, 60)) / 2, 178, HIST_WHEN, 60, C_DIM); e = HIST_NONE; }
        if (b0->tags) { const char *how = brw_tag_empty(); text((BRW_W - tw(how, 60)) / 2, 178, how, 60, C_DIM); e = TAGS_NONE; }
        if (b0->up) { text((BRW_W - tw(UP_HOW, 60)) / 2, 178, UP_HOW, 60, C_DIM); e = UP_NONE_YET; }
        text((BRW_W - tw(e, 60)) / 2, 150, e, 60, C_DIM);
        return;
    }
    for (int r = 0; r < rows; r++) {
        int i = v->top + r;
        if (i >= nit) break;
        const struct item *it = &b0->it[i];
        int y = 54 + r * 32, ty = y + 9;
        rect(0, y, right_x, 31, i == v->cur && !b0->moving ? C_SEL : (r & 1) ? C_ALT : C_BG);
        if (i == v->cur && b0->moving) frame(0, y, right_x, 31, 2, C_WARN);
        if (it->type == I_TRACK) {
            const int on = brw_decks(b0, i), gone = brw_gone(b0, i), used = b0->played >> r & 1;
            const uint16_t dim = i == v->cur ? C_SOFT : C_DIM, txt = used ? dim : gone ? dim : C_TEXT;
            if (used && !on) for (int k = 0; k < 6; k++) rect(8 + 2 * k, ty + (k < 2 ? 6 + 2 * k : 12 - 2 * k + 2), 2, 4, dim);      /* played: a tick */
            for (int d = 0, w; d < DECKS_MOST; d++)
                if (on >> d & 1) { const char c[2] = { (char)('1' + d), 0 }; const int x = 2 + brw_deck_at(on, d, 12, 12, &w); rect(x, y + 6, w, 19, xrr_deck_color(d)); text(x + (w > 10), ty, c, 1, C_BG); }
            int room = b0->info ? b0->mix ? 20 : 26 : b0->mix ? 21 : 27;
            if (b0->place[r]) {                        /* in UP NEXT, at the end of the title's column: NEXT, its sign, or on UP NEXT itself its place */
                const int end = 32 + room * 12 - 2, p = b0->place[r];
                if (p == PLACE_NEXT) { int w = tw("NEXT", 4) + 10; frame(end - w, y + 5, w, 21, 1, dim); text(end - w + 5, ty, "NEXT", 4, gone ? dim : C_TITLE); room -= 1 + (w + 13) / 12; }
                else if (p == PLACE_QUEUED) { for (int k = 0; k < 5; k++) rect(end - UP_SIGN_W + UP_SIGN[k][0], y + 8 + UP_SIGN[k][1], UP_SIGN[k][2], UP_SIGN[k][3], i == v->cur ? C_TEXT : C_VAL); room -= 2; }
                else if (p >= PLACE_TAGGED) { const char *t = brw_tag_place(p); text(end - tw(t, 8), ty, t, 8, dim); room -= 1 + (tw(t, 8) + 11) / 12; }
                else { char t[4]; snprintf(t, sizeof t, "%d", p); text(end - tw(t, 2), ty, t, 2, dim); room -= 3; }
            }
            if (it->stems) {                           /* d30 step 10 (d): a teal four-bar glyph after the title */
                int x = text(32, ty, sp + it->name, room - 2, txt) + 6;
                static const int H[4] = { 6, 12, 8, 10 };
                for (int b = 0; b < 4; b++) rect(x + b * 5, ty + 14 - H[b], 3, H[b], used ? dim : C_STEMMARK);
            } else text(32, ty, sp + it->name, room, txt);
            if (b0->mix) { mix_row(b0, i, ty, used); continue; }
            if (!b0->info) text(368, ty, mid == BY_ARTIST ? sp + it->artist : b0->cols->mid_is[r], more ? 17 : 18, used ? dim : gone ? dim : i == v->cur ? C_TEXT : C_VAL);
            char b[16];
            if (it->bpm_x100) { snprintf(b, sizeof b, BPM1_F, BPM1(it->bpm_x100)); text(bpm_r - tw(b, 6), ty, b, 6, txt); }
            text(key, ty, it->keyt, 4, used ? dim : gone ? dim : b0->fits >> r & 1 ? C_TITLE : C_ON);
            if (b0->info) continue;
            if (last != BY_TIME) {                     /* "": the song has none. Stars as signs, of a day the month */
                const char *w = b0->cols->last_is[r];
                if (last == BY_COLOR && w[0]) { rect(790 - 14, ty, 14, 14, brw_color_rgb(w[0] - '0')); continue; }
                if (last == BY_RATING) snprintf(b, sizeof b, "%.*s", w[0] ? w[0] - '0' : 0, "*****"); else snprintf(b, sizeof b, "%.7s", w);
            } else if (b0->hist) brw_hist_time(b0->hist[i].at, b, sizeof b); else snprintf(b, sizeof b, "%u:%02u", it->secs / 60, it->secs % 60);
            text(790 - tw(b, 8), ty, b, 8, txt);
        } else {
            const char *mark = it->type == I_FOLDER ? "+" : it->type == I_FAV ? "*" : it->type == I_SRC || it->type == I_UP || it->type == I_HOME ? ">" : "";
            text(8, ty, mark, 1, C_VAL);
            char b[48]; brw_count_words(it, b0->info != NULL, b, sizeof b);
            const int max = b0->info ? 32 : 50, room = (last_r - tw(b, 40) - 12 - 32) / 12;
            text(32, ty, sp + it->name, room < max ? room : max, it->type == I_FOLDER ? C_VAL : C_TEXT);
            text(last_r - tw(b, 40), ty, b, 40, C_DIM);
        }
    }
    if (b0->listen && xrr_listen_row && v->cur >= v->top && v->cur < v->top + rows) {        /* the song that is heard, over what its row had there */
        const ui_surface s = { px, BRW_W, BRW_H }; const int y = 54 + (v->cur - v->top) * 32;
        xrr_listen_row(&s, b0->info ? SX_BPM_R - 66 : 368, right_x - 6, y, 31, (ui_ink){ C_SEL, C_TEXT, C_SOFT });
    }
    if (nit > BRW_ROWS) {                       /* scroll bar */
        int h = 256 * BRW_ROWS / nit; if (h < 8) h = 8;
        int y = 54 + (256 - h) * v->top / (nit - BRW_ROWS);
        rect(right_x - 4, 54, 4, 256, C_ALT); rect(right_x - 4, y, 4, h, C_EDGE);
    }
    if (b0->info) {
        const ui_surface s = { px, BRW_W, BRW_H };
        songinfo_original(&s, BRW_INFO_X, 32, BRW_W - BRW_INFO_X, BRW_H - 32, b0->info);
        rect(BRW_INFO_X, 32, 1, BRW_H - 32, C_EDGE);
    }
}

void brw_draw_original(uint16_t *px, const brw_now *b)
{
    draw_list(px, b, b->pan && b->pan->kind == PAN_FIND ? BRW_ROWS - PAN_FIND_ROWS : BRW_ROWS);
    if (b->pan) brw_panel_draw(px, b->pan);
}
