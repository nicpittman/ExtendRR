/* browser_professional.c -- ExtendRR: the MODS browser's drawing, the professional look.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * y 0..29 where we are and the position or a message, 30..31 the title line, 32..53 column
 * names, then 8 rows of 32; with the filters on top (chips.h) their line of 32 and 8 rows of 28. Every part keeps what it last drew and draws again only when that
 * changed, so a turn costs two rows and the position. With INFO on the list ends at BRW_INFO_X and leaves
 * out what the panel beside it says (songinfo.c); the panel is drawn whole when what it is about changes.
 */
#include "../../platform/bpm.h"
#include "best.h"
#include "places.h"
#include "browser_sort.h"
#include "brw_look.h"
#include "taglist.h"
#include "mine.h"
#include "chips.h"
#include "home.h"
#include "../../ui/ui.h"
#include "../../ask/tips.h"
#include "../../ask/listen.h"
#include "../../ask/btnnamed.h"
XRR_MAY_LACK(xrr_tips_empty);
#define EMPTY(which, was) (xrr_tips_empty ? xrr_tips_empty(which, was) : (was))
#include "../../ask/dc_sign.h"
#include "browser_peek.h"
XRR_MAY_LACK(xrr_listen_row);      /* ask/listen.h */
XRR_MAY_LACK(xrr_listen_head);
#pragma weak xrr_listen_hint
#pragma weak xrr_listen_hint_draw
XRR_MAY_LACK(xrr_listen_hint); XRR_MAY_LACK(xrr_listen_hint_draw);
#define LISTENS() (B->listen ? 1 : xrr_listen_hint && xrr_listen_hint() ? 2 : 0)

#define ROWS    BRW_ROWS
#define HEAD_H  30
#define COLS_Y  32
#define COLS_END 54
#define ROW_Y   (B->chips ? COLS_END + BRW_CHIPS_H : COLS_END)
#define ROW_H   (B->chips ? BRW_CHIPS_ROW : 32)
#define POS_W   136                              /* "9999/9999" */
#define X_NAME  42                               /* columns: where they start (_R: where they end) */
#define X_ARTIST 412
#define X_BPM_R 658
#define X_KEY   672
#define X_TIME_R 788
#define M_ARTIST 270                             /* BEST MATCHES */
#define M_KEY    410
#define M_BPM_R  584
#define M_TEMPO_R 656
#define M_WHY    668
#define S_M_KEY  318
#define H_BPM_R  618                             /* HISTORY: room for hours at the end; and for a day */
#define H_KEY    632
#define S_BPM_R  420                             /* beside the info panel; _M_: MIXES WELL */
#define S_NAME_R (S_BPM_R - 68)                  /* the title may go to here */
#define S_KEY    432
#define P_SAYS   290                             /* the opening page: what a row says beside its name */
#define HEAD_F  UI_B                             /* the heading the list goes by */
#define BLOCK(s, x, y, w, h, c) ui_block(s, x, y, w, h, c, UI_BLACK)
#define FRAME(s, x, y, w, h, c) ui_ring(s, x, y, w, h, c, UI_BLACK)
typedef struct { unsigned list; int item; uint8_t cur, decks, played, place, fits; unsigned listen; uint16_t cols; } brwrow;     /* cols: what its two columns show. cur: 2 = it is being moved, 3 = the knob is with the filters */
static struct {
    unsigned list, say;                          /* the title's */
    unsigned info, peek;                         /* the panel's, the other half's */
    int cur, w, top, shift, load, pan, left, high, types, listen, cols;
    brwrow row[ROWS];
    brw_chiprow chips;
} g_was;
static int g_known;                              /* 0: the picture holds something else, draw everything */
static const brw_now *B;                         /* what is being drawn */
static int R;                                    /* where the list ends: BRW_W, BRW_INFO_X or BRW_PEEK_X */
#define NARROW (B->info || B->peek)               /* something stands beside it */
#define LAST_R (R - (BRW_W - X_TIME_R))          /* its last column ends here */
void brw_reset_professional(void) { g_known = 0; }
static const uint16_t MSG_C[] = { [M_HINT] = UI_GREY, [M_DONE] = UI_GREEN, [M_WAIT] = UI_AMBER, [M_FAIL] = UI_RED };      /* the block a message stands on */
static int brw_songs_n(const brw_now *b) { return b->n && b->it[b->n - 1].type == I_WIDE ? b->n - 1 : b->n; }        /* the way on to the whole stick is no song */
static uint16_t msg_c(void) { return MSG_C[B->msgkind]; }
int brw_toast_w_professional(const char *t) { return ui_text_w(&UI_M, t) + 2 * UI_PAD; }
void brw_toast_professional(uint16_t *px, int w, const char *t, int kind)
{
    const ui_surface s = { px, w, BRW_TOAST_H };
    ui_fill(&s, 0, 0, w, BRW_TOAST_H, MSG_C[kind]);
    ui_text(&s, (w - ui_text_w(&UI_M, t)) / 2, (BRW_TOAST_H - UI_M.cap) / 2, &UI_M, t, UI_BLACK, MSG_C[kind]);
}

/* the way here, the last step bright; what does not fit goes from the front */
static void draw_path(const ui_surface *s, int room)
{
    const char *part[MAXFOLD + 4];
    char usb[8], in[72];
    int n = 0, first, x = UI_PAD, y = (HEAD_H - UI_M.cap) / 2, sep = ui_icon_w(UI_I_MORE) + 2 * UI_GAP, w;
    if (B->in) {                       /* SEARCH in one list: which one, and once the letters are gone what was looked for */
        snprintf(in, sizeof in, "IN: %s", B->in);
        part[n++] = brw_cat_name(C_FIND); part[n++] = in;
        if (B->v->lvl == L_TRK && !(B->pan && B->pan->kind == PAN_FIND)) part[n++] = B->v->ctxname;
        goto known;
    }
    part[n++] = "SONGS";
    const int kept = B->v->lvl == L_TRK && B->v->cat == C_HIST && B->v->ctx == HIST_KEPT;      /* IN MEMORY: of no stick */
    if (B->v->lvl > L_SRC && B->v->cat < C_N && !kept) { snprintf(usb, sizeof usb, "USB%d", B->v->src - 1); part[n++] = usb; }
    if (B->v->lvl > L_CAT && !kept) part[n++] = brw_cat_name(B->v->cat);
    if (B->v->lvl >= L_LIST && B->v->cat == C_PLAYLIST) for (int i = 0; i < B->v->nfold; i++) part[n++] = B->v->crumb[i];
    if (B->v->lvl == L_TRK && B->v->cat != C_TRACK && B->v->cat != C_STEMS && (B->v->cat < C_N || B->v->cat == C_MY)) part[n++] = B->v->ctxname;
known:
    w = ui_text_w(&UI_M, part[n - 1]);
    for (first = n - 1; first > 0; first--) {
        int more = ui_text_w(&UI_M, part[first - 1]) + sep;
        if (w + more + (first > 1 ? 24 + sep : 0) > room) break;
        w += more;
    }
    if (first) { x = ui_text(s, x, y, &UI_M, "\x7f", UI_GREY, UI_BAR); x = ui_icon(s, x + UI_GAP, y, UI_I_MORE, UI_GREY) + UI_GAP; }
    for (int i = first; i < n; i++) {
        if (i == n - 1) { x = ui_text_fit(s, x, y, UI_PAD + room - x, &UI_M, part[i], UI_WHITE, UI_BAR); break; }
        x = ui_text(s, x, y, &UI_M, part[i], UI_GREY, UI_BAR) - UI_M.gap;
        x = ui_icon(s, x + UI_GAP, y, UI_I_MORE, UI_GREY) + UI_GAP;
    }
    if (B->tags) brw_tag_head(s, x, UI_PAD + room, HEAD_H);
    else if (B->v->cat == C_MY && B->v->lvl >= L_LIST) brw_my_head(s, x, UI_PAD + room, HEAD_H);
    if (B->up && B->n > 1 && !B->moving && x + 2 * UI_PAD + ui_text_w(&UI_S, "SHIFT + TURN: move") <= UI_PAD + room) ui_text(s, x + 2 * UI_PAD, (HEAD_H - UI_S.cap) / 2, &UI_S, "SHIFT + TURN: move", UI_GREY, UI_BAR);
}

/* BEST MATCHES: the deck they are for, its key and BPM, large, and its genre; then what else counts, as far as it fits */
static void draw_for(const ui_surface *s, int room)
{
    const brw_mix *m = B->mix;
    const int y = (HEAD_H - UI_M.cap) / 2, yl = (HEAD_H - UI_L.cap) / 2, ys = (HEAD_H - UI_S.cap) / 2; int x = UI_PAD;
    char t[16];
    if (m->deck < 0) { ui_text(s, x, y, &UI_M, "BEST MATCHES", UI_WHITE, UI_BAR); return; }
    x = ui_text(s, x, y, &UI_M, m->song ? "SONGS THAT FIT" : "BEST MATCHES FOR", UI_GREY, UI_BAR) + (m->song ? UI_PAD : UI_GAP);
    if (!m->song) { ui_deck(s, x, 3, HEAD_H - 6, m->deck); x += UI_DECK_W + UI_PAD; }
    if (!m->keyt[0]) x = ui_text(s, x, y, &UI_M, "KEY ?", UI_AMBER, UI_BAR) + UI_PAD;
    else x = ui_text(s, x, yl, &UI_L, m->keyt, UI_WHITE, UI_BAR) + UI_PAD;
    if (m->bpm) { brw_mix_bpm(m->bpm, t, sizeof t); x = ui_text(s, x, yl, &UI_L, t, UI_WHITE, UI_BAR) + UI_PAD; }
    else x = ui_text(s, x, y, &UI_M, "BPM ?", UI_AMBER, UI_BAR) + UI_PAD;
    if (m->genre[0] && x + ui_text_w(&UI_M, m->genre) <= UI_PAD + room) x = ui_text(s, x, y, &UI_M, m->genre, UI_WHITE, UI_BAR) + UI_PAD;
    static const char *const NOTE[2][2] = { { "NOT PLAYING", "NOT PLAYING" }, { "MASTER TEMPO OFF", "MT OFF" } };
    for (int i = 0; i < 2; i++) for (int k = 0; k < 2 && (i ? m->mtoff : !m->plays); k++) {
        if (x + ui_text_w(&UI_S, NOTE[i][k]) > UI_PAD + room) continue;
        x = ui_text(s, x, ys, &UI_S, NOTE[i][k], UI_AMBER, UI_BAR) + UI_PAD; break;
    }
}

/* SHIFT is held: what the knob does now, in place of the way here */
static void draw_shift(const ui_surface *s, int room)
{
    const int y = (HEAD_H - UI_M.cap) / 2; char t[96];
    int x = ui_text(s, UI_PAD, y, &UI_M, "SHIFT + TURN: sort", UI_WHITE, UI_BAR) + 2 * UI_PAD;
    if (!B->order->push[0]) return;
    snprintf(t, sizeof t, "SHIFT + PUSH: %s", B->order->push);
    ui_text_fit(s, x, y, UI_PAD + room - x, &UI_M, t, UI_WHITE, UI_BAR);
}
static int shifted(void) { return B->order && B->n && B->order->shift; }

static void draw_head(const ui_surface *s)
{
    int y = (HEAD_H - UI_M.cap) / 2, types = B->pan && B->pan->kind == PAN_FIND, whole = g_was.list != B->list || g_was.types != types || g_was.say != B->say || g_was.left != B->left || g_was.shift != shifted() || (shifted() && g_was.cur != B->v->cur);
    if (!whole && (B->msg[0] || g_was.cur == B->v->cur)) return;
    g_was.list = B->list; g_was.types = types; g_was.say = B->say; g_was.cur = B->v->cur; g_was.left = B->left;
    const int sign = B->msg[0] ? 0 : deck_sign(NULL, 0, 0, 0, B->left);
    int box = B->msg[0] ? ui_text_w(&UI_M, B->msg) + 2 * UI_PAD : B->mix ? ui_text_w(&UI_M, "200/200") + UI_PAD + UI_GAP : POS_W;      /* BEST MATCHES: never more than 200 */
    if (sign) box += sign + UI_PAD;
    if (whole) { ui_fill(s, 0, 0, BRW_W - box, HEAD_H, UI_BAR); (shifted() ? draw_shift : B->mix ? draw_for : draw_path)(s, BRW_W - box - 2 * UI_PAD); }
    ui_fill(s, BRW_W - box, 0, box, HEAD_H, B->msg[0] ? msg_c() : UI_BAR);
    char pos[24];
    if (B->msg[0]) ui_text(s, BRW_W - box + UI_PAD, y, &UI_M, B->msg, UI_BLACK, msg_c());      /* a solid block, not only a colour */
    else if (brw_songs_n(B)) { const int m = brw_songs_n(B); snprintf(pos, sizeof pos, "%d/%d", B->v->cur < m ? B->v->cur + 1 : m, m); ui_text_right(s, X_TIME_R - (sign ? sign + UI_PAD : 0), y, &UI_M, pos, UI_GREY, UI_BAR); }
    if (sign) deck_sign(s, X_TIME_R - sign, 5, HEAD_H - 10, B->left);
}

/* A song list's headings. The one it goes by stands in a solid block with an arrow, always; while SHIFT is held a thin
 * frame shows where the knob can go. x: where the letters start, end: where they end instead. Returns the x after it. */
static int head_w(const char *t, int arrow) { return ui_text_w(&HEAD_F, t) + (arrow ? 15 : 0) + 12; }
static int head_on(const ui_surface *s, int x, const char *t, int arrow, int room)
{
    int w = head_w(t, arrow); if (w > room) w = room;
    const int y = COLS_Y + (20 - HEAD_F.cap) / 2, a = x + w - 15;
    BLOCK(s, x, COLS_Y, w, 20, UI_CYAN);
    ui_text_fit(s, x + 6, y, w - 12, &HEAD_F, t, UI_BLACK, UI_CYAN);
    for (int k = 0; arrow && k < 5; k++) ui_fill(s, a + 4 - k, COLS_Y + (arrow > 0 ? 7 + k : 12 - k), 1 + 2 * k, 1, UI_BLACK);
    return x + w;
}
static void head(const ui_surface *s, int x, int end, int by, const char *t)
{
    const brw_order *o = B->order;
    const int on = o && o->by == by, w = on ? head_w(t, 1) - 12 : ui_text_w(&UI_S, t);
    if (end) x = end - w;
    if (on) { head_on(s, x - 6, t, o->down ? -1 : 1, BRW_W); return; }
    if (o && o->shift && B->n && o->can >> by & 1) FRAME(s, x - 6, COLS_Y, w + 12, 20, UI_GREY);
    ui_text(s, x, COLS_Y + 5, &UI_S, t, UI_GREY, UI_BLACK);
}
static int long_end(void) { return B->hist || B->cols->last == BY_DATE; }           /* the last column needs more room than TIME */
static void draw_songs(const ui_surface *s)
{
    const brw_order *o = B->order;
    const int mix = B->mix != NULL, artist = mix ? M_ARTIST : X_ARTIST, last = B->cols->last, next = !B->info ? artist : mix ? S_M_KEY : S_NAME_R;
    const int bpm_r = mix ? B->info ? 0 : M_BPM_R : B->info ? S_BPM_R : long_end() ? H_BPM_R : X_BPM_R, key = mix ? B->info ? S_M_KEY : M_KEY : B->info ? S_KEY : long_end() ? H_KEY : X_KEY;
    int x = X_NAME;
    /* what has no column here stands before them all; so does the filter */
    if (o && o->only[0]) x = head_on(s, 6, o->only, 0, next - 20) + 14;
    else if (o && (o->by == BY_LIST || (o->by == BY_BPM && !bpm_r) || (o->by == BY_TIME && mix) || (B->info && (o->by == BY_ARTIST || o->by == BY_TIME || o->by >= BY_RATING))))
        x = head_on(s, 6, mix && o->by == BY_LIST ? "BEST" : brw_by_name[o->by], o->by == BY_LIST ? 0 : o->down ? -1 : 1, next) + 14;
    if (x < X_NAME) x = X_NAME;
    if (x + head_w("TITLE", 1) < next) head(s, x, 0, BY_TITLE, "TITLE");
    if (!B->info) head(s, artist, 0, B->cols->mid, brw_col_name(B->cols->mid, 0));
    if (bpm_r) head(s, 0, bpm_r, BY_BPM, "BPM");
    head(s, key, 0, BY_KEY, "KEY");
    if (mix) ui_text_right(s, B->info ? LAST_R : M_TEMPO_R, COLS_Y + 5, &UI_S, "TEMPO", UI_GREY, UI_BLACK);
    if (mix && !B->info) ui_text(s, M_WHY, COLS_Y + 5, &UI_S, "WHY", UI_GREY, UI_BLACK);
    if (!mix && !B->info) head(s, 0, X_TIME_R, last, B->hist ? "SET TIME" : brw_col_name(last, 1));
}

static void draw_cols(const ui_surface *s)
{
    int y = COLS_Y + 5;
    ui_fill(s, 0, COLS_Y, R, COLS_END - COLS_Y - 1, UI_BLACK); ui_fill(s, 0, COLS_END - 1, R, 1, B->n ? UI_LINE : UI_BLACK);
    if ((B->hist || B->mix) && !B->n) return;
    if (B->listen && xrr_listen_head) xrr_listen_head(s, COLS_Y, R);
    else if (B->v->lvl == L_TRK && LISTENS() == 2 && xrr_listen_hint_draw && xrr_listen_hint_draw(s, COLS_Y, R)) ;
    else if (B->v->lvl == L_TRK) draw_songs(s);
    else if (B->n) {
        ui_text(s, X_NAME, y, &UI_S, B->v->lvl == L_SRC ? "SOURCE" : B->v->lvl == L_CAT ? "CATEGORY" : B->v->cat == C_FIND ? "LAST SEARCHES" : brw_cat_name(B->v->cat), UI_GREY, UI_BLACK);
        if (B->v->lvl != L_CAT && !(B->v->lvl == L_LIST && B->v->cat == C_FIND)) ui_text_right(s, LAST_R, y, &UI_S, "SONGS", UI_GREY, UI_BLACK);
    }
}

/* How it fits: the key in a block (solid = the same, outline = related) and, where there is room, in small letters how it
 * relates; the tempo change; and what else there is to know: between two keys, half the tempo, or the best reason */
static void draw_fit(const ui_surface *s, int y, const struct item *it, const mix_fit *f, int used, ui_ink in)
{
    static const char *const REL[MIX_RELS] = { "SAME", "REL", "UP 1", "DN 1", "BOOST", "" };
    static const uint16_t C[MIX_RELS] = { UI_GREEN, UI_GREEN, UI_GREEN, UI_GREEN, UI_AMBER, UI_GREY };
    const int dark = in.bg != UI_BLACK, known = f->rel != MIX_NOKEY, solid = f->rel == MIX_SAME, h = ROW_H - 1, ty = y + (h - UI_M.cap) / 2, sy = y + (h - UI_S.cap) / 2, kx = B->info ? S_M_KEY : M_KEY;
    const char *key = known ? it->keyt : "KEY ?";
    const uint16_t c = dark ? UI_BLACK : C[f->rel];
    const int w = ui_text_w(&UI_M, key) + 2 * UI_GAP, rx = kx + w + UI_GAP, end = B->info ? LAST_R - 66 : M_BPM_R - 63;
    char b[16];
    if (used) {                                   /* played already: the whole row is quiet, the key relation too */
        ui_text(s, kx + (known ? UI_GAP : 0), ty, &UI_M, key, UI_DIM, in.bg);
        if (rx + ui_text_w(&UI_S, REL[f->rel]) <= end) ui_text(s, rx, sy, &UI_S, REL[f->rel], UI_DIM, in.bg);
        brw_mix_tempo(f, b, sizeof b); ui_text_right(s, B->info ? LAST_R : M_TEMPO_R, ty, &UI_M, b, UI_DIM, in.bg);
        if (B->info) return;
        brw_mix_bpm(it->bpm_x100, b, sizeof b); ui_text_right(s, M_BPM_R, ty, &UI_M, b, UI_DIM, in.bg);
        ui_text_fit(s, M_WHY, sy, X_TIME_R - M_WHY, &UI_S, brw_mix_why(f), UI_DIM, in.bg);
        return;
    }
    if (solid) ui_block(s, kx, y + (h - UI_PILL_H) / 2, w, UI_PILL_H, c, in.bg);
    else if (known) ui_ring(s, kx, y + (h - UI_PILL_H) / 2, w, UI_PILL_H, c, in.bg);
    ui_text(s, kx + (known ? UI_GAP : 0), ty, &UI_M, key, solid ? dark ? UI_WHITE : UI_BLACK : c, solid ? c : in.bg);
    if (rx + ui_text_w(&UI_S, REL[f->rel]) <= end) ui_text(s, rx, sy, &UI_S, REL[f->rel], dark ? UI_BLACK : UI_GREY, in.bg);
    brw_mix_tempo(f, b, sizeof b); ui_text_right(s, B->info ? LAST_R : M_TEMPO_R, ty, &UI_M, b, in.text, in.bg);
    if (B->info) return;                         /* the panel says the rest */
    brw_mix_bpm(it->bpm_x100, b, sizeof b); ui_text_right(s, M_BPM_R, ty, &UI_M, b, in.sub, in.bg);
    ui_text_fit(s, M_WHY, sy, X_TIME_R - M_WHY, &UI_S, brw_mix_why(f), dark ? UI_BLACK : f->off ? UI_AMBER : f->same >= BEST_SET && !f->beat ? UI_WHITE : UI_GREY, in.bg);
}

/* in UP NEXT, ending at x = right: NEXT, its sign, or on UP NEXT itself its place; returns where it starts */
static int draw_place(const ui_surface *s, int right, int y, int p, ui_ink in)
{
    char t[4];
    if (p >= PLACE_TAGGED) return brw_tag_mark(s, right, y, ROW_H - 1, p, in.sub, in.bg);
    if (p == PLACE_NEXT) {
        int w = ui_text_w(&UI_B, "NEXT") + 2 * UI_GAP;
        ui_ring(s, right - w, y + (ROW_H - 1 - UI_PILL_H) / 2, w, UI_PILL_H, in.bg == UI_BLACK ? UI_GREY : UI_BLACK, in.bg);
        ui_text(s, right - w + UI_GAP, y + (ROW_H - 1 - UI_B.cap) / 2, &UI_B, "NEXT", in.text, in.bg);
        return right - w;
    }
    if (p == PLACE_QUEUED) {
        for (int k = 0; k < 5; k++) ui_fill(s, right - UP_SIGN_W + UP_SIGN[k][0], y + (ROW_H - 1 - UP_SIGN_H) / 2 + UP_SIGN[k][1], UP_SIGN[k][2], UP_SIGN[k][3], in.sub);
        return right - UP_SIGN_W;
    }
    snprintf(t, sizeof t, "%d", p);
    ui_text_right(s, right, y + (ROW_H - 1 - UI_M.cap) / 2, &UI_M, t, in.sub, in.bg);
    return right - ui_text_w(&UI_M, "99");
}

/* a key that goes with the song that plays: green, the same key in a block. On the light bar: black, the block turned round */
static void draw_key(const ui_surface *s, int x, int y, const char *t, int fits, int used, ui_ink in)
{
    const int ty = y + (ROW_H - 1 - UI_M.cap) / 2, dark = in.bg != UI_BLACK, w = ui_text_w(&UI_M, t) + 10;
    if (used) { ui_text(s, x, ty, &UI_M, t, UI_DIM, in.bg); return; }       /* played: no green, no block */
    if (fits < 2) { ui_text(s, x, ty, &UI_M, t, fits && !dark ? UI_GREEN : in.text, in.bg); if (fits && dark) ui_fill(s, x, ty + UI_M.cap + 3, w - 10, 2, in.text); return; }
    ui_block(s, x - 5, y + (ROW_H - 1 - UI_PILL_H) / 2, w, UI_PILL_H, dark ? UI_BLACK : UI_GREEN, in.bg);
    ui_text(s, x, ty, &UI_M, t, dark ? UI_WHITE : UI_BLACK, dark ? UI_BLACK : UI_GREEN);
}

/* the last column when it is not TIME. t: "" = the song has none, and nothing is there */
static void draw_last(const ui_surface *s, int y, const char *t, uint16_t c, ui_ink in)
{
    static const uint16_t STAR[11] = { 0x020, 0x020, 0x070, 0x070, 0x7ff, 0x3fe, 0x1fc, 0x0f8, 0x1fc, 0x1dc, 0x306 };
    const int by = B->cols->last, n = t[0] - '0', h = ROW_H - 1;
    if (!t[0]) return;
    if (by == BY_RATING) for (int k = 0, x = X_TIME_R - 63, top = y + (h - 11) / 2; k < 5; k++, x += 13) {      /* the others a dot */
        if (k >= n) { ui_fill(s, x + 4, top + 4, 3, 3, in.bg == UI_BLACK ? UI_DIM : c); continue; }
        for (int r = 0; r < 11; r++) for (int q = 0; q < 11; q++) if (STAR[r] >> (10 - q) & 1) ui_fill(s, x + q, top + r, 1, 1, c);
    } else if (by == BY_COLOR) ui_block(s, X_TIME_R - UI_M.cap, y + (h - UI_M.cap) / 2, UI_M.cap, UI_M.cap, brw_color_rgb(n), in.bg);
    else { const ui_font *f = by == BY_DATE ? &UI_S : &UI_M; ui_text_right(s, X_TIME_R, y + (h - f->cap) / 2, f, t, c, in.bg); }
}

static void draw_track(const ui_surface *s, int y, const struct item *it, int decks, int played, int place, int fits, ui_ink in)
{
    char b[16];
    const int used = played & 1;                  /* played already: every word of the row is grey */
    int bpm_r = B->info ? S_BPM_R : long_end() ? H_BPM_R : X_BPM_R, key = B->info ? S_KEY : long_end() ? H_KEY : X_KEY;
    const int r = (int)(it - B->it) - B->v->top, mid = B->cols->mid, last = B->cols->last;
    int ty = y + (ROW_H - 1 - UI_M.cap) / 2, w = (B->info ? B->mix ? S_M_KEY : S_NAME_R : B->mix ? M_ARTIST : X_ARTIST) - UI_GAP - X_NAME;
    ui_ink row = in;
    if (used) row.text = row.sub = UI_DIM;
    if (place) w = draw_place(s, X_NAME + w - 4, y, place, row) - UI_GAP - X_NAME;
    if (played & 2) w = draw_place(s, X_NAME + w - 4, y, PLACE_TAGGED, row) - UI_GAP - X_NAME;      /* on TAG LIST */
    for (int d = 0, n; d < DECKS_MOST; d++) if (decks >> d & 1) { const int x = 6 + brw_deck_at(decks, d, UI_DECK_W + 2, UI_DECK_W, &n); ui_deck_as(s, x, ty - 2, n, UI_M.cap + 4, d); }
    if (used && !decks) ui_icon(s, UI_PAD, y + (ROW_H - 1 - ui_icon_h(UI_I_DONE)) / 2, UI_I_DONE, row.sub);
    if (it->stems) {                              /* d30 step 10 (d): the four-bar glyph after the title */
        int x = ui_text_fit(s, X_NAME, ty, w - UI_GAP - ui_icon_w(UI_I_STEMS), &UI_M, B->text + it->name, row.text, row.bg) + UI_GAP - UI_M.gap;
        ui_icon(s, x, ty + UI_M.cap - ui_icon_h(UI_I_STEMS), UI_I_STEMS, used ? UI_DIM : row.bg == UI_BLACK ? UI_STEMS : row.text);
    } else ui_text_fit(s, X_NAME, ty, w, &UI_M, B->text + it->name, row.text, row.bg);
    const int by = B->order ? B->order->by : 0, ax = B->mix ? M_ARTIST : X_ARTIST;        /* what the list goes by is a little brighter */
    if (!B->info) ui_text_fit(s, ax, ty, (B->mix ? M_KEY - UI_GAP : bpm_r - 70) - ax, &UI_M, mid == BY_ARTIST ? B->text + it->artist : B->cols->mid_is[r], (by == BY_ARTIST || by >= BY_RATING) && by != last ? row.text : row.sub, row.bg);
    if (B->mix) { draw_fit(s, y, it, &B->mix->fit[it->cnt], used, row); return; }
    if (it->bpm_x100) { snprintf(b, sizeof b, BPM1_F, BPM1(it->bpm_x100)); ui_text_right(s, bpm_r, ty, &UI_M, b, row.text, row.bg); }
    draw_key(s, key, y, it->keyt, it->keyt[0] ? fits : 0, used, row);
    if (B->info) return;
    if (last != BY_TIME) { draw_last(s, y, B->cols->last_is[r], by == last ? row.text : row.sub, row); return; }
    if (B->hist) brw_hist_time(B->hist[it - B->it].at, b, sizeof b); else snprintf(b, sizeof b, "%u:%02u", it->secs / 60, it->secs % 60);
    ui_text_right(s, X_TIME_R, ty, &UI_M, b, by == BY_TIME ? row.text : row.sub, row.bg);
}

/* PUSH on a song: which deck. Below its row, or above; with many lines and little room on either side it moves over that row, and stays within the list */
#define LD_H 30                                  /* one of its lines */
#define LD_LOW 26                                /* and no lower than this: a finger's width of words, not a stack of them */
#define LD_AIR 60                                /* ON AIR, at the right */
#define ON_AIR UI_RGB(255, 40, 32)               /* the red of CDJ View, as under the list (deckfoot.c) */
static void draw_load(const ui_surface *s)
{
    static const char *const WHAT[] = { "LOAD DECK 1", "LOAD DECK 2", "LOAD DECK 3", "LOAD DECK 4" };
    const int decks = B->load_decks < 2 ? 2 : B->load_decks > 4 ? 4 : B->load_decks;
    const int other = B->mix && B->mix->other, hear = B->load_hear, all = decks + (B->load_off != 0);          /* all: with Deck 4 in grey */
    const int n = all + other + hear, w = (other ? 206 : 190) + (B->load_air ? LD_AIR : 0), r = B->v->cur - B->v->top, at = ROW_Y + r * ROW_H, x = X_NAME + 24;
    const int up = r * ROW_H, down = (ROWS - 1 - r) * ROW_H, below = down >= n * LD_H + 7 || down >= up;
    const int fit = ((below ? down : up) - 8) / n, lh = fit < LD_LOW ? LD_LOW : fit < LD_H ? fit : LD_H, h = n * lh + 5, last_y = ROW_Y + ROWS * ROW_H - h - 1;
    const int to = below ? at + ROW_H + 2 : at - h - 3, y = to > last_y ? last_y : to < ROW_Y ? ROW_Y : to;
    ui_fill(s, x, y, w, h, UI_BLACK); ui_outline(s, x, y, w, h, 2, UI_CYAN);
    for (int k = 0; k < n; k++) {
        const int ly = y + 2 + k * lh, ty = ly + (lh - UI_M.cap) / 2, d = k - hear, on = B->load == (d < 0 ? BRW_LOAD_HEAR : d + 1), last = k == n - 1, no = d >= decks && d < all;
        const uint16_t fg = on ? UI_BLACK : no ? UI_GREY : UI_WHITE, bg = on ? UI_SELECT : UI_BLACK;
        ui_fill(s, x + 2, ly, w - 4, lh + last, bg);
        if (d < 0) { ui_text(s, x + 12 + UI_DECK_W + 10, ty, &UI_M, "PREVIEW", fg, bg); ui_icon(s, x + 12, ly + (lh - ui_icon_h(UI_I_PHONES)) / 2, UI_I_PHONES, fg); continue; }
        if (d == all) { ui_fill(s, x + 2, ly, w - 4, 1, UI_LINE); ui_deck(s, ui_text(s, x + 12, ty, &UI_M, "MATCHES FOR", fg, bg) + UI_GAP, ty - 2, UI_M.cap + 4, B->mix->other - 1); continue; }
        ui_deck(s, x + 12, ty - 2, UI_M.cap + 4, d);
        ui_text(s, x + 12 + UI_DECK_W + 10, ty, &UI_M, no ? "DECK 4 IS OFF" : WHAT[d], fg, bg);
        if (no || !(B->load_air >> d & 1)) continue;
        const int a = ui_text_w(&UI_S, "ON AIR") + 8; ui_fill(s, x + w - 6 - a, ly + 5, a, lh - 10, ON_AIR); ui_text(s, x + w - 2 - a, ly + (lh - UI_S.cap) / 2, &UI_S, "ON AIR", UI_WHITE, ON_AIR);
    }
}

/* the button on the player that opens the same thing, small on its row as in the menu (menu/buttons.c). Where the name is the button's own (USB1, TAG LIST) it needs none */
XRR_MAY_LACK(btn_named);
static int entry_key(const ui_surface *s, int end, int y, int h, const struct item *it, ui_ink in)      /* where it begins */
{
    char t[28]; const char *does = it->type == I_UP && !it->key ? "Up Next" : it->type == I_CAT && it->key == C_FIND ? "Search" : NULL;
    if (!does || !btn_named || btn_named(does, t, sizeof t) != 1) return end;
    return ui_text_right(s, end, y + (h - UI_S.cap) / 2, &UI_S, t, in.sub, in.bg) - UI_GAP;
}
static void draw_entry(const ui_surface *s, int y, const struct item *it, ui_ink in)
{
    static const uint8_t CAT_ICON[C_N] = { UI_I_NOTE, UI_I_LIST, UI_I_PERSON, UI_I_MIX, UI_I_CLOCK, UI_I_FIND, UI_I_LIST, UI_I_LIST, UI_I_LIST, UI_I_LIST, UI_I_LIST, UI_I_LIST, UI_I_LIST, UI_I_LIST, UI_I_LIST, UI_I_LIST };
    ui_icon_id ic = it->type == I_SRC || it->type == I_STOCK ? UI_I_USB : it->type == I_WORD || it->type == I_WIDE ? UI_I_FIND : it->type == I_FOLDER ? UI_I_FOLDER : it->type == I_ARTIST ? UI_I_PERSON
                  : it->type == I_FAV ? UI_I_STAR : it->type == I_HOME ? it->key == HOME_MIX ? UI_I_MIX : it->key == HOME_MY || it->key == HOME_KEPT || it->key == HOME_STEMS || it->key == HOME_STEMS2 ? UI_I_LIST : UI_I_CLOCK : it->type == I_CAT ? (ui_icon_id)CAT_ICON[it->key < C_N ? it->key : 0] : it->type == I_HIST && it->key == HIST_NOW ? UI_I_CLOCK : UI_I_LIST;
    int h = ROW_H - 1, ty = y + (h - UI_M.cap) / 2, x = LAST_R - ui_icon_w(UI_I_MORE);
    ui_icon(s, UI_PAD, y + (h - ui_icon_h(ic)) / 2, ic, in.sub);
    const int says = B->v->lvl == L_SRC && it->artist && !NARROW, star = it->type == I_PLAYLIST || it->type == I_FOLDER ? it->stems : 0;
    char b[48]; brw_count_words(it, NARROW, b, sizeof b);
    const int cx = x - 2 * UI_GAP - ui_text_w(&UI_M, b) - UI_GAP, kx = NARROW ? x - 80 : entry_key(s, cx < x - 72 ? cx : x - 72, y, h, it, in);      /* cx: the count begins behind it, the button's name ends before it */
    int end = NARROW ? x - 80 : X_NAME + 620;
    if (cx - (star ? UI_GAP + ui_icon_w(UI_I_STAR) : 0) < end) end = cx - (star ? UI_GAP + ui_icon_w(UI_I_STAR) : 0);
    const int nx = ui_text_fit(s, X_NAME, ty, (says ? P_SAYS - UI_GAP : end) - X_NAME, &UI_M, B->text + it->name, in.text, in.bg);
    end = kx < x - 80 ? kx : x - 80;
    if (says) ui_text_fit(s, P_SAYS, ty, (cx < end ? cx : end) - P_SAYS, &UI_M, B->text + it->artist, in.sub, in.bg);       /* the opening page */
    if (star) ui_icon(s, nx + UI_GAP, y + (h - ui_icon_h(UI_I_STAR)) / 2, UI_I_STAR, in.sub);
    ui_icon(s, x, y + (h - ui_icon_h(UI_I_MORE)) / 2, UI_I_MORE, in.sub);
    if (b[0]) ui_text_right(s, x - 2 * UI_GAP, ty, &UI_M, b, in.sub, in.bg);
}

void brw_draw_professional(uint16_t *px, const brw_now *b)
{
    B = b; R = b->info ? BRW_INFO_X : b->peek ? BRW_PEEK_X : BRW_W;
    const ui_surface s = { px, BRW_W, BRW_H };
    int scrolls = B->n > ROWS, w = R - (scrolls ? UI_SCROLL + 3 : 0); const uint16_t cols = (uint16_t)(B->cols->mid | B->cols->last << 8);
    if (!g_known) {
        memset(&g_was, 0xff, sizeof g_was);       /* matches nothing */
        g_known = 1;
        ui_fill(&s, 0, HEAD_H, BRW_W, 2, UI_CYAN);
    }
    if (g_was.list != B->list || g_was.w != w || g_was.shift != shifted() || g_was.listen != LISTENS() || g_was.cols != cols) { draw_cols(&s); g_was.top = -1; g_was.listen = LISTENS(); g_was.cols = cols; }      /* before draw_head, which notes the list */
    draw_head(&s); g_was.shift = shifted();
    const int asks = B->load ? B->load | B->load_decks << 4 | B->load_off << 8 | (int)B->load_air << 12 : 0;
    if (g_was.load != asks) { g_was.load = asks; memset(g_was.row, 0xff, sizeof g_was.row); }      /* what the box had covered */
    const int over = !B->pan ? 0 : B->pan->kind | B->pan->n << 4 | (B->pan->big[0] ? 256 : 0), types = B->pan && B->pan->kind == PAN_FIND, rows = types ? ROWS - PAN_FIND_ROWS : ROWS;
    if (g_was.pan != over) {                      /* the same for what lies over the list: it may have covered the headings and the panel too */
        g_was.pan = over; g_was.info = g_was.peek = 0; g_was.top = -1; memset(&g_was.chips, 0xff, sizeof g_was.chips); memset(g_was.row, 0xff, sizeof g_was.row);
        ui_fill(&s, w, ROW_Y, R - w, ROWS * ROW_H, UI_BLACK); draw_cols(&s);
    }
    if (g_was.w != w) {                           /* the rows and what is right of them */
        g_was.w = w; g_was.top = -1; g_was.info = g_was.peek = 0; memset(&g_was.chips, 0xff, sizeof g_was.chips);
        memset(g_was.row, 0xff, sizeof g_was.row);
        ui_fill(&s, w, ROW_Y, R - w, ROWS * ROW_H, UI_BLACK);
    }
    if (g_was.high != ROW_H) { g_was.high = ROW_H; g_was.top = -1; memset(g_was.row, 0xff, sizeof g_was.row); memset(&g_was.chips, 0xff, sizeof g_was.chips); ui_fill(&s, w, COLS_END, R - w, ROWS * 32, UI_BLACK); }
    if (B->chips && memcmp(&g_was.chips, B->chips, sizeof g_was.chips)) { g_was.chips = *B->chips; brw_chips_draw(&s, COLS_END, R, B->chips); }
    if (B->info && g_was.info != B->info->seq) {
        g_was.info = B->info->seq;
        songinfo_professional(&s, BRW_INFO_X, COLS_Y, BRW_W - BRW_INFO_X, BRW_H - COLS_Y, B->info);
        ui_fill(&s, BRW_INFO_X, COLS_Y, 2, BRW_H - COLS_Y, UI_LINE);
    }
    if (B->peek && g_was.peek != B->peek->seq) { g_was.peek = B->peek->seq; brw_peek_draw(&s, BRW_PEEK_X, COLS_Y, ROW_Y, ROW_H, B->peek); }
    if (!B->n) {
        if (g_was.row[0].list == B->list) { if (B->pan) brw_panel_draw(px, B->pan); return; }
        memset(g_was.row, 0xff, sizeof g_was.row);
        g_was.row[0].list = B->list;
        ui_fill(&s, 0, ROW_Y, BRW_W, ROWS * ROW_H, UI_BLACK);
        const char *big = B->v->lvl == L_SRC ? "NO LIBRARY" : EMPTY(TE_LIST, "EMPTY"), *small = B->v->lvl == L_SRC ? "Insert a stick with a rekordbox export" : EMPTY(TE_LIST_HOW, "BACK: back");
        char why[32], more[64];
        if (B->loads) { big = "LOADING SONGS"; snprintf(more, sizeof more, "USB%d is being read. Its songs appear automatically", B->loads - 1); small = more; }
        else if (B->chips && B->chips->on) { big = "NO SONG FITS"; small = "BACK: all songs"; }
        else if (B->mix) { brw_mix_empty(B->mix, why, more); big = why; small = more; }
        else if (B->hist) { big = HIST_NONE; small = HIST_WHEN; }
        else if (B->up) { big = UP_NONE_YET; small = brw_tag_on() ? "HOLD TAG TRACK on a song to add it" : UP_HOW; }
        else if (B->tags) { big = TAGS_NONE; small = brw_tag_empty(); }
        else if (types || (B->v->cat == C_FIND && B->v->lvl == L_LIST)) { big = B->in ? "SEARCH THIS LIST" : "SEARCH"; small = "Title, artist, album, label and comment"; }
        else if (B->v->cat == C_MY) { big = "NO SONG IN IT YET"; small = "MENU on a song, then: Add to playlist"; }
        else if (brw_hist_empty(B->v)) small = brw_hist_empty(B->v);
        ui_text(&s, (BRW_W - ui_text_w(&UI_L, big)) / 2, 146, &UI_L, big, UI_WHITE, UI_BLACK);
        ui_text(&s, (BRW_W - ui_text_w(&UI_M, small)) / 2, 180, &UI_M, small, UI_GREY, UI_BLACK);
        if (B->pan) brw_panel_draw(px, B->pan);
        return;
    }
    for (int r = 0; r < rows; r++) {
        int i = B->v->top + r, y = ROW_Y + r * ROW_H;
        const struct item *it = i < B->n ? &B->it[i] : NULL;
        brwrow now = { B->list, it ? i : -2, i == B->v->cur && !types ? B->chips && B->chips->cur >= 0 ? 3 : 1 + (B->moving != 0) : 0, it ? (uint8_t)brw_decks(B, i) : 0, (B->played >> r & 1) | (B->tagged >> r & 1) << 1, B->place[r], (B->fits >> r & 1) + (B->fits >> (r + 8) & 1), it && it->type == I_TRACK && i == B->v->cur ? B->listen : 0, cols }, *was = &g_was.row[r];
        if (was->list == now.list && was->item == now.item && was->cur == now.cur && was->decks == now.decks && was->played == now.played && was->place == now.place && was->fits == now.fits && was->listen == now.listen && was->cols == now.cols) continue;
        *was = now;
        if (!it) { ui_fill(&s, 0, y, w, ROW_H, UI_BLACK); continue; }
        ui_ink in = ui_row(&s, 0, y, w, ROW_H, now.cur == 2 ? UI_EDITING : now.cur == 1 ? UI_SELECTED : UI_IDLE, !(it->type == I_TRACK && brw_gone(B, i)));
        if (it->type == I_TRACK) draw_track(&s, y, it, now.decks, now.played, now.place, now.fits, in); else draw_entry(&s, y, it, in);
        if ((it->type == I_HOME || it->type == I_FAV) && i + 1 < B->n && B->it[i + 1].type != I_HOME && B->it[i + 1].type != I_FAV) ui_fill(&s, 0, y + ROW_H - 2, w, 2, UI_CYAN);      /* below: the sticks */
        if (now.cur == 3) ui_outline(&s, 0, y, w, ROW_H - 1, 1, UI_GREY);        /* LOAD still means this song */
        if (now.listen && xrr_listen_row) xrr_listen_row(&s, B->info ? S_NAME_R : B->mix ? M_ARTIST : X_ARTIST, w, y, ROW_H - 1, in);
        if (B->order && i + 1 == B->order->cut && i + 1 < B->n) ui_fill(&s, 0, y + ROW_H - 2, w, 2, UI_CYAN);      /* below: from elsewhere on the stick */
    }
    if (B->load) draw_load(&s);
    if (scrolls && !types && g_was.top != B->v->top) ui_scroll(&s, R - UI_SCROLL, ROW_Y, ROWS * ROW_H, B->v->top, ROWS, B->n);
    g_was.top = B->v->top;
    if (B->pan) brw_panel_draw(px, B->pan);
}
