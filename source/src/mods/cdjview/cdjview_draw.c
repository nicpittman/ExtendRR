/* cdjview_draw.c -- ExtendRR: CDJ View, the layouts and what gets redrawn.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A pane is a deck, in the order of a CDJ's screen: track, phase meter, waveform, time, tempo and BPM, overview and
 * key. A layout is only a table of rectangles. DOUBLE has two panes, half the screen each. SINGLE has one over the
 * whole width, with larger numbers and a box for the other deck. The extras take their room from the waveform: the
 * other deck's above it, on the same playhead and time scale; and in SINGLE the next 64 bars below it. The others say in the
 * waveform itself which section comes, so that nothing is there twice.
 * STACKED has two rows over the whole width: the numbers fold up into the title's line, and deck 2 is deck 1 mirrored, so that the
 * waveforms lie against each other in the middle. VERTICAL is the same, turned: what comes is above, letters and the whole song stand
 * on the outer side. Wherever two decks' waveforms touch, their red lines are one line when the beats are together (lane_geom.meet).
 * The phase meter is an extra in every layout.
 *
 * With CDJV_X_CLASSIC there is no waveform: cdjview_classic.c has a layout and pieces of its own, and only a deck's number, its title's line and SINGLE's box are from here.
 *
 * Each piece is drawn in two steps. First everything its pixels depend on is written into a small
 * "view" record. If the record equals the last one, the piece is left alone; otherwise it is drawn
 * from that record only, and its rectangle goes into rect[]. So the record is the proof that
 * nothing else can change the picture, and tests/cdjview_test.c compares with full redraws.
 */
#include <string.h>
#include "cdjview_upright.h"
#include "cdjview_classic.h"
#include "cdjview_file.h"
#include "../keep/keep_sign.h"
#include "../../core/xrr_span.h"

/* -------------------------------- layout ---------------------------------- */
struct pane { struct cdjv_rect num, head, meter, lane[2], ahead, left, time, tempo, bpm, over, key; };        /* lane: 0 the pane's own deck, 1 the other */
struct layout { int panes, rows, up, now, show, extra, colors; struct pane p[2]; struct cdjv_rect other, foot; };       /* now: the white line's row in the upright meter; show: the deck in the first pane of SINGLE; other: the box for the one that is not */
#define R(x, y, w, h) (struct cdjv_rect){ (int16_t)(x), (int16_t)(y), (int16_t)(w), (int16_t)(h) }
enum { FOOT_H = 22, HEAD_H = 40, GAP = 4, METER_H = 22, THIN_H = 62, AHEAD_H = 28, DATA_Y = 304, DATA_H = 58, KEY_W = 62,
       WIDE_DATA_H = 62, WIDE_KEY_W = 82, METER_Y = 2 + HEAD_H + GAP, LANE_Y = METER_Y + METER_H + GAP, AIR_W = 5, NUM_W = 34 + 2 + AIR_W,
       ROW_H = 228, ROW_X = 52, ROW_W = CDJV_W - 4 - ROW_X, ROW_LANE_H = 116, ROW_OVER_H = 65, ROW_METER = 9,
       UP_Y = 46, UP_LEN = 340, UP_W = 264, UP_RAIL = 36, UP_OVER_W = CDJV_LANE_W + 4 - UP_W - UP_RAIL, UP_KEY_W = 56, UP_METER = 28 };        /* the waveforms go beyond their pane, to the middle of the screen */
_Static_assert(CDJV_LANE_W - KEY_W - 6 == 5 * AHEAD_BARS && CDJV_WIDE_W - WIDE_KEY_W - 6 == 11 * AHEAD_BARS && 11 * AHEAD_BARS <= STRIP_MAX, "the 64 bars are as wide as the overview");
_Static_assert(2 * ROW_H == CDJV_H - FOOT_H - 2 && ROW_H == 2 + HEAD_H + 2 + ROW_OVER_H + 3 + ROW_LANE_H, "STACKED: two decks, and their waveforms touch");
_Static_assert(ROW_W <= STRIP_MAX && UP_LEN <= STRIP_MAX, "every overview has room for its columns");
_Static_assert(UP_LEN <= CDJV_WIDE_W && UP_LEN * (UP_W / 2) <= CDJV_WIDE_W * (CDJV_EXT_MAX + CDJV_THIN_MAX) / 2, "an upright ring fits where a pane's two lying ones do");

static void row_head(struct pane *p, int y) { p->head = R(ROW_X, y, 278, HEAD_H); p->time = R(336, y, 148, HEAD_H); p->tempo = R(486, y, 82, HEAD_H); p->bpm = R(576, y, 160, HEAD_H); p->key = R(740, y, 56, HEAD_H); }
static void make_rows(struct layout *l)                         /* STACKED: title, whole song, waveform; then deck 2's the other way round. The phase meter stands above the two waveforms and takes 9 rows from each */
{
    int off = l->extra & CDJV_X_METER ? ROW_METER : 0, lane = ROW_LANE_H - off, seam = ROW_H + off, end = 2 * ROW_H;
    if (off) l->p[1].meter = R(ROW_X, seam - lane - 2 * off - 1, ROW_W, 2 * off - 2);         /* deck 2's: the other one, deck 1, is above it there too */
    for (int i = 0; i < 2; i++) {
        struct pane *p = &l->p[i]; int y = i ? end - 2 - HEAD_H : 2;
        p->num = R(0, i ? seam + 1 : 0, 40 + 2 + AIR_W, i ? end - seam - 1 : seam - 1); row_head(p, y);
        p->lane[0] = R(ROW_X, i ? seam : seam - lane, ROW_W, lane); p->over = R(ROW_X, i ? y - 2 - ROW_OVER_H : y + HEAD_H + 2, ROW_W, ROW_OVER_H);
    }
}
static void make_dj(struct layout *l)                           /* STACKED without the whole song, in the lower half or in the upper part. The phase meter is the line above it all */
{
    enum { EACH = 1 + HEAD_H + 1, DJ_END = CDJV_H - FOOT_H - 1 };
    int on = l->extra & CDJV_X_METER, FROM = l->rows == 3 ? 0 : CDJV_DJ_Y, END = l->rows != 3 ? DJ_END : CDJV_TOP_H - (l->extra & CDJV_X_LESS ? CDJV_LESS_H : 0), TOP = FROM + (on ? 19 : 1), LOW = (END - TOP - 2 * EACH) / 2, SEAM = TOP + EACH + LOW;
    _Static_assert((DJ_END - CDJV_DJ_Y - 1 - 2 * EACH) % 2 == 0 && (CDJV_TOP_H - 1 - 2 * EACH) % 2 == 0 && CDJV_LESS_H % 2 == 0, "DJ, TOP: two decks, and their waveforms touch");
    if (on) l->p[1].meter = R(ROW_X, FROM + 1, ROW_W, 16);
    for (int i = 0; i < 2; i++) {
        struct pane *p = &l->p[i]; int y = i ? SEAM + LOW + 1 : TOP + 1;
        row_head(p, y); p->num = R(0, i ? SEAM + 1 : TOP, 40 + 2 + AIR_W, i ? END - 1 - SEAM : SEAM - TOP - 1);
        p->lane[0] = R(ROW_X, i ? SEAM : SEAM - LOW, ROW_W, LOW);
    }
}
static void make_columns(struct layout *l)                      /* VERTICAL. The phase meter is one for both: it stands between the two waveforms and takes 14 columns from each */
{
    int off = l->extra & CDJV_X_METER ? UP_METER / 2 : 0;
    if (off) l->p[1].meter = R(CDJV_W / 2 - off, UP_Y, 2 * off, UP_LEN);
    for (int i = 0; i < 2; i++) {
        struct pane *p = &l->p[i]; int x = CDJV_PANE_X(i), r = x + CDJV_LANE_W, y = UP_Y + UP_LEN + 6;
        p->num = R(x, 2, NUM_W, HEAD_H - 2); p->head = R(x + NUM_W, 2, CDJV_LANE_W - NUM_W - UP_KEY_W - 6, HEAD_H); p->key = R(r - UP_KEY_W, 2, UP_KEY_W, HEAD_H);
        p->over = R(i ? r - UP_OVER_W : x, UP_Y, UP_OVER_W, UP_LEN); p->lane[0] = R(i ? CDJV_W / 2 + off : x + UP_OVER_W + 4, UP_Y, UP_RAIL + UP_W - off, UP_LEN);
        p->time = R(x, y, 152, DATA_H); p->tempo = R(x + 152, y, 108, DATA_H); p->bpm = R(x + 266, y, 122, DATA_H);
    }
}
int cdjv_lane_length(int layout) { return layout == CDJV_STACKED || layout >= CDJV_DJ ? ROW_W : layout == CDJV_VERTICAL ? UP_LEN : layout == CDJV_SINGLE ? CDJV_WIDE_W : CDJV_LANE_W; }
static void make_layout(const struct cdjv_state *s, struct layout *l)
{
    int wide = s->layout == CDJV_SINGLE, w = wide ? CDJV_WIDE_W : CDJV_LANE_W, side = wide ? WIDE_KEY_W : KEY_W, strip = w - side - 6;
    int data_h = wide ? WIDE_DATA_H : DATA_H, over_y = DATA_Y + data_h + GAP, over_h = CDJV_H - FOOT_H - GAP - over_y;
    memset(l, 0, sizeof *l);
    l->panes = wide ? 1 : 2; l->show = wide ? s->show & 1 : 0; l->extra = s->extra; l->colors = xrr_deck_look();
    l->foot = R(0, CDJV_H - FOOT_H, CDJV_W, FOOT_H); l->rows = s->layout == CDJV_STACKED ? 1 : s->layout == CDJV_DJ ? 2 : s->layout == CDJV_TOP ? 3 : 0; l->up = s->layout == CDJV_VERTICAL;
    if (CLASSIC(s)) { for (int i = 0; i < l->panes; i++) cls_layout(s, i, &l->p[i].num, &l->p[i].head, &l->other); return; }
    if (l->rows == 3) l->foot = R(0, 0, 0, 0);                   /* the page below says what the Beat FX does */
    if (l->rows) { (l->rows > 1 ? make_dj : make_rows)(l); return; }
    if (l->up) { make_columns(l); if (l->p[1].meter.h) l->now = s->playhead_q8 < 256 ? UP_LEN - 1 - (UP_LEN - 1) * s->playhead_q8 / 256 : 0; return; }
    for (int i = 0; i < l->panes; i++) {
        struct pane *p = &l->p[i]; int x = CDJV_PANE_X(i), r = x + w, end = DATA_Y - GAP, y = s->extra & CDJV_X_METER ? LANE_Y : METER_Y;
        p->num = R(x, 2, NUM_W, HEAD_H - 2); p->head = R(x + NUM_W, 2, w - NUM_W, HEAD_H); if (y == LANE_Y) p->meter = R(x, METER_Y, w, METER_H);
        if (s->extra & CDJV_X_OTHER) { p->lane[1] = R(x, y, w, THIN_H); y += THIN_H; }
        if (wide && s->extra & CDJV_X_SECTIONS) { end -= AHEAD_H; p->ahead = R(x, end, strip, AHEAD_H); p->left = R(r - side, end, side, AHEAD_H); end -= GAP; }
        p->lane[0] = R(x, y, w, end - y);
        if (wide) { p->time = R(x, DATA_Y, 200, data_h); p->tempo = R(r - 286, DATA_Y, 126, data_h); p->bpm = R(r - 150, DATA_Y, 150, data_h); l->other = R(x + 212, DATA_Y, 284, data_h); }
        else { p->time = R(x, DATA_Y, 152, data_h); p->tempo = R(x + 152, DATA_Y, 108, data_h); p->bpm = R(x + 266, DATA_Y, 122, data_h); }
        p->over = R(x, over_y, strip, over_h); p->key = R(r - side, over_y, side, over_h);
    }
}

/* --------------------------------- views ---------------------------------- */
#define TITLE_N 72
struct num_v    { uint8_t active, use, rests, plays, loaded, air, fader; };        /* rests: STACKED's tall bar while the other deck is chosen; air: with the fader's strip; fader: rows of it */
struct head_v   { uint8_t loaded, slip, rev, loop, flac, dim_title, dim_artist, red, air, bad, word; int16_t disk; char source[20], beats[12], stems[20], own[8], msg[32], title[TITLE_N], artist[TITLE_N]; };       /* word: "BPM" stands before own; msg: only where no phase meter as high as a line takes it */
struct time_v   { uint8_t on, tenth, warn, left, play; char t[10]; };         /* play: 0 unknown, 1 stopped, 2 playing; warn: END_* */
struct tempo_v  { uint8_t on, range; char t[10]; };
struct bpm_v    { uint8_t on, master, sync, hidden; char whole[6], part[4]; };
struct left_v   { uint8_t on, n, next; };                      /* next: its kind, when rekordbox names it */
struct other_v  { struct num_v num; uint8_t on, play, warn, master, bad, dim, flac; char title[40], msg[32], t[10], bpm[8]; };
struct key_v    { uint8_t quantize, mtempo, fits, small; char key[9]; };          /* small: one of the two keys on the screen does not fit in large letters, so neither has them */

struct priv {
    uint32_t valid;
    struct layout l;
    struct num_v num[2]; struct head_v head[2]; struct meter_view meter[2]; struct time_v time[2]; struct tempo_v tempo[2]; struct bpm_v bpm[2]; struct key_v key[2];
    struct left_v left[2]; struct ahead_view ahead[2]; struct ahead_cols acols[2]; struct foot_view foot; struct other_v other;
    struct lane_view lane[2][2]; struct over_view over[2];      /* all by pane; lanes: then 0 its own deck, 1 the other */
    struct ring_key ring[2][2]; struct over_cols cols[2];
    struct cls_shown classic[2];
};
_Static_assert(sizeof(struct priv) <= sizeof ((struct cdjv_canvas *)0)->priv, "cdjv_canvas.priv is too small");

void copy_text(char *out, size_t cap, const char *in, size_t n)
{
    size_t i = 0;
    for (; i < n && i + 1 < cap && in[i]; i++) out[i] = in[i];
    out[i] = 0;
}
char *put_num(char *p, uint32_t v, int digits)
{
    char t[10]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 10);
    while (n < digits) t[n++] = '0';
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
static void put_time(char *p, uint32_t ms, int digits)           /* m:ss */
{
    uint32_t sec = ms / 1000;
    p = put_num(p, sec / 60 > 999 ? 999 : sec / 60, digits); *p++ = ':'; put_num(p, sec % 60, 2);
}

void loop_text(char *t, size_t cap, uint32_t beats_x32)   /* "LOOP 4", "LOOP 1/2", or "LOOP" */
{
    char n[8] = "";
    if (beats_x32 && beats_x32 < 32 && 32 % beats_x32 == 0) { n[0] = '1'; n[1] = '/'; put_num(n + 2, 32 / beats_x32, 1); }
    else if (beats_x32 && beats_x32 % 32 == 0 && beats_x32 < 32 * 10000) put_num(n, beats_x32 / 32, 1);
    memcpy(t, "LOOP ", 6);
    if (n[0]) copy_text(t + 5, cap - 5, n, sizeof n); else t[4] = 0;
}
/* by what is muted, in the words of the stems page */
static const char *const STEMS[] = { "", "NO VOICE", "NO DRUMS", "NO VOICE, DRUMS", "NO MELODY", "NO VOICE, MELODY", "NO DRUMS, MELODY", "ALL STEMS OFF" };
static const char *const STEMS_SHORT[] = { "", "NO V", "NO D", "NO V,D", "NO M", "NO V,M", "NO D,M", "NO STEMS" };      /* beside a sign about the stick, where the words would run into it */
static int wide(const struct cdjv_rect *r) { return r->w > CDJV_LANE_W; }
static int says(const struct cdjv_deck *k) { return k->have & CDJV_MSG && k->msg[0]; }
/* a chip whose right edge is at right; -> where the next one ends. v NULL = measure */
static int chip_left(struct cv *v, int right, int y, int h, const char *t, uint16_t c, int filled)
{
    right -= cv_chip(v, 0, 0, 0, t, 0, 0);
    if (v) cv_chip(v, right, y, h, t, c, filled);
    return right - 5;
}
#define ON_AIR 6                                                /* of 256: a fader just off its stop does not count */
static void num_resolve(const struct cdjv_state *s, const struct cdjv_deck *k, const struct cdjv_rect *r, struct num_v *v)
{
    v->loaded = k->loaded; v->plays = k->loaded && k->have & CDJV_PLAY && k->playing; v->air = s->extra & CDJV_X_AIR;
    if (v->air && k->loaded && k->have & CDJV_MIX) v->fader = (uint8_t)((k->level > 256 ? 256 : k->level) * r->h / 256);
}
static void num_draw(struct cv *v, const struct cdjv_rect *r, const struct num_v *n, int d)       /* bold black line inside it: the deck DECK 1/2 has chosen; no song there: a white frame */
{
    const char t[2] = { (char)('1' + d), 0 }; int w = r->w - 2 - AIR_W, x = r->x + r->w - AIR_W; uint16_t ink = T_DIM, c = T_BG;
    if (n->loaded) c = xrr_deck_tile(d, xrr_deck_set == DECK_NEUTRAL && n->plays ? TILE_PLAYS : n->rests || (xrr_deck_set == DECK_NEUTRAL && !n->use) ? TILE_OTHER : TILE_USE, &ink);
    cv_rect(v, r->x + w, r->y, r->w - w, r->h, T_BG);
    cv_rect(v, r->x, r->y, w, r->h, c);
    if (!n->loaded) cv_frame(v, r->x, r->y, w, r->h, n->active ? T_TEXT : T_EDGE); else if (n->active) cv_chosen(v, r->x, r->y, w, r->h);
    cv_text_mid(v, r->x, r->y, w, r->h, t, T_KEY, ink);
    if (n->air) { cv_rect(v, x, r->y, AIR_W, r->h - n->fader, T_PANEL); cv_rect(v, x, r->y + r->h - n->fader, AIR_W, n->fader, T_AIR); }
}

/* The end of the track. A deck that stands there has amber digits. While it plays they are red, and the time and the title bar
 * flash red as on the player: once a second for the last 30 s, twice for the last 15. By the time left, so all parts flash together */
#define END_WARN_MS 30000
#define END_FAST_MS 15000
enum { END_NONE, END_STANDS, END_DARK, END_LIT };
static int end_of(const struct cdjv_deck *k)
{
    if (!k->loaded || !(k->have & CDJV_ELAPSED) || !(k->have & CDJV_TOTAL) || k->total_ms < k->elapsed_ms) return END_NONE;
    uint32_t left = k->total_ms - k->elapsed_ms;
    if (left >= END_WARN_MS) return END_NONE;
    if (!(k->have & CDJV_PLAY) || !k->playing) return END_STANDS;
    return left / (left < END_FAST_MS ? 250 : 500) & 1 ? END_LIT : END_DARK;
}
static uint16_t end_ink(int warn) { return warn == END_NONE || warn == END_LIT ? T_TEXT : warn == END_STANDS ? T_WARN : T_MEM; }

/* the title's row: title, what the deck does; below: stick, artist, muted stems, the track's own BPM once the slider makes a difference */
#define INSET 5
static int head_signs(struct cv *v, int right, int y, const struct head_v *h)         /* -> where the title has to end */
{
    right = cdjv_file_chip(v, right, y, 18, h->flac);
    if (h->loop) right = chip_left(v, right, y, 18, h->beats, T_LOOP, 1);
    if (h->slip) right = chip_left(v, right, y, 18, "SLIP", T_SLIP, h->slip == 2);      /* filled only while it slips */
    if (h->rev) right = chip_left(v, right, y, 18, "REV", T_WARN, 1);
    return right;
}
static int head_notes(struct cv *v, int right, int y, const struct head_v *h)         /* -> where the artist has to end */
{
    if (h->air) right = chip_left(v, right, y, 17, "ON AIR", T_AIR, 1) - 3;
    if (h->own[0]) {
        right -= cv_text_w(h->own, T_S); if (v) cv_text(v, right, y + 2, h->own, T_S, h->red ? T_TEXT : T_DIM);
        if (h->word) { right -= cv_text_w("BPM", T_CHIP) + 4; if (v) cv_text(v, right, y + 5, "BPM", T_CHIP, h->red ? T_TEXT : T_DIM); }
        right -= 10;
    }
    if (h->stems[0]) right = chip_left(v, right, y, 17, h->stems, T_TEXT, 0) - 3;
    return right;
}
static uint32_t tenths(uint32_t bpm_x100) { return bpm_x100 / 10 + (bpm_x100 % 10 >= 5); }
static char *put_tenths(char *p, uint32_t t) { p = put_num(p, t / 10, 1); *p++ = '.'; return put_num(p, t % 10, 1); }
static int bare_source(const char *s) { return strstr(s, "NOT PROTECTED") != NULL; }                 /* "USB1 NOT PROTECTED": as RESCUE, but only a frame */
static int out_source(const char *s) { return !strncmp(s, "STICK OUT", 9) || !strncmp(s, "OUT", 3); }     /* "STICK OUT 1:20 LEFT": the same frame */
static int memory_source(const char *s) { return strstr(s, "MEMORY") || strstr(s, "BACK") || !strncmp(s, "RESCUE", 6) || bare_source(s) || out_source(s); }      /* "FROM MEMORY", "USB1 IS BACK", "RESCUE" */
#define DISK_W (UI_DISK + 5)
static int source_w(const struct head_v *h) { return (h->disk ? DISK_W : 0) + (memory_source(h->source) ? cv_chip(NULL, 0, 0, 0, h->source, 0, 0) : cv_text_w(h->source, T_S)); }
static void disk_fill(void *v, int x, int y, int w, int h, uint16_t c) { cv_rect(v, x, y, w, h, c); }
static void short_source(char *s)                /* "USB1 NOT PROTECTED" -> "NOT PROTECTED", "USB1 40%" -> "40%", "USB1 IS BACK" -> "BACK", "FROM MEMORY" -> "MEMORY", "STICK OUT 1:20 LEFT" -> "OUT 1:20" */
{
    char *left = strstr(s, " LEFT"), *is = strstr(s, " IS "), *from = is ? is + 3 : !strncmp(s, "USB", 3) || !strncmp(s, "FROM ", 5) ? strchr(s, ' ') : !strncmp(s, "STICK ", 6) ? s + 5 : NULL;
    if (left) *left = 0;
    if (from) memmove(s, from + 1, strlen(from + 1) + 1);
}
static void head_resolve(const struct cdjv_state *s, const struct cdjv_deck *k, const struct cdjv_rect *r, struct head_v *v)
{
    if ((s->layout >= CDJV_STACKED || !(s->extra & CDJV_X_METER)) && says(k)) { copy_text(v->msg, sizeof v->msg, k->msg, sizeof k->msg); v->bad = k->msg_bad != 0; }
    v->loaded = k->loaded;
    if (!k->loaded) return;
    v->red = end_of(k) == END_LIT;
    v->slip = k->have & CDJV_SLIP && k->slipping ? 2 : k->slip_armed != 0;
    v->rev = k->reverse != 0;
    v->air = s->extra & CDJV_X_AIR && k->have & CDJV_MIX && k->level >= ON_AIR;
    v->flac = (uint8_t)cdjv_file_on(s, k);
    copy_text(v->stems, sizeof v->stems, STEMS[k->stems_off & 7], 20);
    v->loop = k->have & CDJV_LOOP && k->loop_active;
    if (v->loop) loop_text(v->beats, sizeof v->beats, k->have & CDJV_LOOP_BEATS ? k->loop_beats_x32 : 0);
    if (k->have & CDJV_SOURCE) { copy_text(v->source, sizeof v->source, k->source, sizeof k->source); v->disk = (int16_t)k->disk; }
    if (!k->hide && !k->no_bpm && (k->have & CDJV_BPM) && (k->have & CDJV_BPM_OWN) && k->bpm_own_x100 < 100000 && tenths(k->bpm_own_x100) && tenths(k->bpm_own_x100) != tenths(k->bpm_x100)) put_tenths(v->own, tenths(k->bpm_own_x100));
    int wt = head_signs(NULL, r->w, 0, v) - 6 - INSET, wa, src = v->source[0] ? source_w(v) + 12 : 0;
    v->word = v->own[0] != 0; wa = head_notes(NULL, r->w, 0, v) - INSET - src;
    if (v->word && wa < 60) { v->word = 0; wa = head_notes(NULL, r->w, 0, v) - INSET - src; }          /* the word goes before the artist does */
    for (int step = 0; step < 3 && wa < 0 && (v->disk || memory_source(v->source)); step++) { /* a small cell: the sign about the stick has to stand free */
        if (step == 0) short_source(v->source); else if (step == 1) v->own[0] = 0; else if (v->stems[0]) copy_text(v->stems, sizeof v->stems, STEMS_SHORT[k->stems_off & 7], 20);
        src = source_w(v) + 12; wa = head_notes(NULL, r->w, 0, v) - INSET - src;
    }
    if (k->have & CDJV_TITLE && k->title && k->title[0] && !cv_fit(v->title, TITLE_N, k->title, 256, wide(r) ? T_M : T_S, wt)) { cv_fit(v->title, TITLE_N, "TITLE NOT DISPLAYED", 256, wide(r) ? T_M : T_S, wt); v->dim_title = 1; }
    if (wa >= 40 && k->have & CDJV_ARTIST && k->artist && k->artist[0] && !cv_fit(v->artist, TITLE_N, k->artist, 256, T_S, wa)) { cv_fit(v->artist, TITLE_N, "ARTIST NOT DISPLAYED", 256, T_S, wa); v->dim_artist = 1; }
}
static void head_draw(struct cv *v, const struct cdjv_rect *r, const struct head_v *h)
{
    int right = r->x + r->w, x = r->x + INSET, big = wide(r); uint16_t dim = h->red ? T_TEXT : T_DIM;
    cv_rect(v, r->x, r->y, r->w, r->h, h->red ? T_END : T_BG);
    if (!h->red && h->loaded) cv_rect(v, r->x, r->y, r->w, 21, T_NAVY);
    cv_text(v, x, r->y + (big ? 1 : 3), h->title, big ? T_M : T_S, h->dim_title ? dim : T_TEXT);
    head_signs(v, right, r->y + 1, h);
    if (h->msg[0]) { msg_draw(v, r->x, r->y + 21, r->w, r->h - 21, h->msg, h->bad); return; }
    if (h->source[0]) {
        if (h->disk) { ks_disk(v, disk_fill, x, r->y + 24, h->disk, T_TEXT, h->red ? T_NAVY : T_EDGE, T_WARN, h->red ? T_TEXT : T_END); x += DISK_W; }
        if (memory_source(h->source)) {                                         /* FROM MEMORY, RESCUE: a sign one can find at once, like ON AIR, not small grey text */
            int rescue = !strncmp(h->source, "RESCUE", 6);
            x += cv_chip(v, x, r->y + 22, 17, h->source, rescue || bare_source(h->source) || out_source(h->source) ? T_WARN : T_TEXT, rescue) + 8;
        } else x = cv_text(v, x, r->y + 24, h->source, T_S, dim) + 12;
    }
    cv_text(v, x, r->y + 24, h->artist, T_S, dim);
    head_notes(v, right, r->y + 22, h);
}

/* the numbers' cells: a size larger where the row is higher; in the title's line (STACKED) smaller, and without their names.
 * Labels 3 below the top, digits 6 above the end */
static int in_line(const struct cdjv_rect *r) { return r->h < DATA_H; }
#define BIG   (r->h > DATA_H ? T_BIG2 : in_line(r) ? T_LOW2 : T_BIG)
#define LOW   (r->h > DATA_H ? T_LOW2 : in_line(r) ? T_M : T_LOW)
#define LABEL (r->y + 3)
#define DOWN(font) (r->y + r->h - 6 - cv_text_h(font))          /* standing on one line */

static void time_resolve(const struct cdjv_state *s, const struct cdjv_deck *k, struct time_v *v)
{
    if (!k->loaded) return;
    v->on = 1;
    v->play = (uint8_t)(k->have & CDJV_PLAY ? k->playing ? 2 : 1 : 0);
    if (!(k->have & CDJV_ELAPSED)) return;
    int total = k->have & CDJV_TOTAL && k->total_ms >= k->elapsed_ms;
    v->left = total && !(s->show_elapsed >> (k - s->deck) & 1);
    uint32_t ms = v->left ? k->total_ms - k->elapsed_ms : k->elapsed_ms;
    put_time(v->t, ms, 2);
    v->tenth = (uint8_t)(ms / 100 % 10);
    v->warn = (uint8_t)end_of(k);
}
static void play_draw(struct cv *v, int x, int y, int play)
{
    if (play == 2) for (int i = 0; i < 12; i++) cv_rect(v, x + i, y + i / 2, 1, 14 - 2 * (i / 2), T_OK);
    if (play == 1) { cv_rect(v, x, y, 4, 14, T_WARN); cv_rect(v, x + 8, y, 4, 14, T_WARN); }
}
#define TIME_X (in_line(r) ? 28 : 2)                            /* the digits; the play sign stands before them or above. In STACKED no word fits: a minus says that it is the time left */
static void time_draw(struct cv *v, const struct cdjv_rect *r, const struct time_v *t)
{
    cv_rect(v, r->x, r->y, r->w, r->h, t->warn == END_LIT ? T_END : T_BG);
    if (!t->on) return;
    char f[3] = { '.', (char)('0' + t->tenth), 0 };
    const char *m = t->t[0] ? t->t : "--:--";
    uint16_t c = !t->t[0] ? T_DIM : end_ink(t->warn);
    const char *label = !t->t[0] ? "TIME" : t->left ? "REMAIN" : "ELAPSED";
    if (in_line(r)) { play_draw(v, r->x + 1, DOWN(T_S), t->play); if (t->left && t->t[0]) cv_rect(v, r->x + 17, DOWN(T_LOW2) + cv_text_h(T_LOW2) / 2 - 1, 8, 3, c); }
    else play_draw(v, cv_text(v, r->x + 2, LABEL, label, T_S, t->warn == END_LIT ? T_TEXT : T_DIM) + 8, LABEL, t->play);
    int big = t->t[0] && t->t[2] != ':' ? LOW : BIG;            /* 100 minutes and more: narrower */
    int x = cv_text(v, r->x + TIME_X, DOWN(big), m, big, c);
    if (t->t[0]) cv_text(v, x, DOWN(LOW), f, LOW, c);
}
/* where the tenths are: the digits before them have a fixed width */
static int tenth_rect(const struct time_v *t, struct cdjv_rect *r)
{
    if (!t->t[0]) return 0;
    int big = t->t[2] != ':' ? LOW : BIG, w = cv_text_w(t->t, big) + cv_inter[big].gap;
    int right = r->x + r->w;
    r->x = (int16_t)(r->x + TIME_X + w); r->w = (int16_t)(right - r->x); r->y = (int16_t)DOWN(LOW); r->h = (int16_t)(cv_text_h(LOW) + 1);
    return 1;
}

static void tempo_resolve(const struct cdjv_deck *k, struct tempo_v *v)
{
    if (!k->loaded) return;
    v->on = 1;
    if (!k->hide && k->have & CDJV_PITCH && k->pitch_x100 > -100000 && k->pitch_x100 < 100000) {
        uint32_t a = (uint32_t)(k->pitch_x100 < 0 ? -k->pitch_x100 : k->pitch_x100); char *p = v->t;
        *p++ = k->pitch_x100 < 0 ? '-' : '+';
        p = put_num(p, a / 100, 1); if (a < 10000) *p++ = '.';
        if (a < 1000) put_num(p, a % 100, 2); else if (a < 10000) put_num(p, a / 10 % 10, 1);       /* three digits fit */
    }
    if (k->have & CDJV_RANGE) v->range = k->range;
}
static void tempo_draw(struct cv *v, const struct cdjv_rect *r, const struct tempo_v *t)
{
    int right = r->x + r->w, room = right;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (!t->on) return;
    if (t->range) {                                             /* the slider's range, drawn as the plus-or-minus it is */
        char n[8]; put_num(n, t->range, 1);
        const char *w = t->range == 100 ? "WIDE" : n; int tw = cv_text_w(w, T_S), x = right - tw - 3, pm = t->range != 100, pad = pm ? 19 : 3;
        room = x - pad;
        cv_rect(v, room, r->y + 1, right - room, 17, T_PANEL);
        cv_text(v, x, LABEL, w, T_S, T_TEXT);
        if (pm) { cv_rect(v, x - 14, r->y + 7, 8, 2, T_TEXT); cv_rect(v, x - 11, r->y + 4, 2, 8, T_TEXT); cv_rect(v, x - 14, r->y + 14, 8, 2, T_TEXT); }
    }
    if (r->x + cv_text_w("TEMPO", T_S) + 4 <= room) cv_text(v, r->x, LABEL, "TEMPO", T_S, T_DIM);      /* beside WIDE in DOUBLE there is no room */
    if (!t->t[0]) return;
    int pc = cv_text_w("%", T_S), font = in_line(r) ? T_S : LOW;
    cv_text(v, right - pc - 3 - cv_text_w(t->t, font), DOWN(font), t->t, font, T_TEXT);
    cv_text(v, right - pc, DOWN(T_S), "%", T_S, T_DIM);
}

/* in a frame, as on a CDJ; amber for the tempo master */
static void bpm_resolve(const struct cdjv_deck *k, struct bpm_v *v)
{
    if (!k->loaded) return;
    v->on = 1;
    v->hidden = k->hide || k->no_bpm;
    if (!v->hidden && k->have & CDJV_BPM && k->bpm_x100 && k->bpm_x100 < 100000) { put_num(v->whole, tenths(k->bpm_x100) / 10, 1); v->part[0] = '.'; put_num(v->part + 1, tenths(k->bpm_x100) % 10, 1); }
    v->master = k->have & CDJV_MASTER && k->master; v->sync = !v->master && k->have & CDJV_SYNC && k->sync;          /* one word in one place: the master says MASTER */                   /* off and unknown: no lamp */
}
static void bpm_draw(struct cv *v, const struct cdjv_rect *r, const struct bpm_v *b)
{
    int right = r->x + r->w, room = right; uint16_t c = b->master ? T_MASTER : T_TEXT;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (!b->on) return;
    cv_frame(v, r->x, r->y, r->w, r->h, b->master ? T_MASTER : T_EDGE);
    if (in_line(r)) {                                           /* before the number instead of above it */
        if (b->master) cv_chip(v, r->x, r->y, 17, "MASTER", T_MASTER, 1);
        if (b->sync) cv_chip(v, r->x, r->y + r->h - 17, 17, "SYNC", T_TEXT, 1);
        if (b->master) room = r->x;
    } else {
        if (b->master) room = chip_left(v, room, r->y, 17, "MASTER", T_MASTER, 1);
        if (b->sync) room = chip_left(v, room, r->y, 17, "SYNC", T_TEXT, 1);
    }
    if (r->x + 11 + cv_text_w("BPM", T_S) <= room) cv_text(v, r->x + 7, r->y + 4, "BPM", T_S, T_DIM);
    if (b->hidden) { cv_text(v, right - 7 - cv_text_w("HIDDEN", T_S), DOWN(T_S), "HIDDEN", T_S, T_DIM); return; }
    if (!b->whole[0]) { cv_text(v, right - 7 - cv_text_w("---", BIG), DOWN(BIG), "---", BIG, T_DIM); return; }
    int wp = cv_text_w(b->part, LOW);
    cv_text(v, right - 7 - wp - cv_inter[BIG].gap - cv_text_w(b->whole, BIG), DOWN(BIG), b->whole, BIG, c);
    cv_text(v, right - 7 - wp, DOWN(LOW), b->part, LOW, c);
}

/* beside the overview: the two settings, when on, and the key at a size that reads from afar */
static int key_name(const struct cdjv_deck *k, const struct cdjv_rect *r, char *t, size_t cap)      /* 1 = it fits in large letters */
{
    memset(t, 0, cap);
    if (!k->loaded || !(k->have & CDJV_KEY)) return 1;
    copy_text(t, cap, k->key, sizeof k->key);
    for (char *p = t; cv_text_w(t, T_M) > r->w && *p; p++) if (*p == '/' && p != t) memset(p, 0, (size_t)(t + cap - p));       /* "F#m/Gbm" is too wide: the first name */
    return cv_text_w(t, T_KEY) <= r->w;
}
static void key_resolve(const struct cdjv_state *s, const struct cdjv_deck *k, const struct cdjv_rect *r, struct key_v *v)
{
    if (!k->loaded) return;
    v->fits = s->extra & CDJV_X_KEY && s->key_fits && !(k->have & CDJV_MASTER && k->master);       /* the tempo master's is the one the others are measured by */
    v->quantize = k->have & CDJV_QUANTIZE && k->quantize; v->mtempo = k->have & CDJV_MTEMPO && k->master_tempo;
    v->small = !key_name(k, r, v->key, sizeof v->key);
    char t[sizeof v->key]; if (s->layout == CDJV_DOUBLE && !v->small) v->small = !key_name(&s->deck[k == s->deck], r, t, sizeof t);
}
static void key_draw(struct cv *v, const struct cdjv_rect *r, const struct key_v *k)
{
    int right = r->x + r->w, h = in_line(r) ? 16 : 18, s = !in_line(r) && !k->small ? T_KEY : cv_text_w(k->key, T_M) <= r->w ? T_M : T_S;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (k->quantize) cv_chip(v, r->x, r->y, h, "Q", T_MEM, 0);
    if (k->mtempo) cv_chip(v, right - cv_chip(v, 0, 0, 0, "MT", 0, 0), r->y, h, "MT", T_MEM, 0);
    cv_text(v, right - cv_text_w(k->key, s), DOWN(s), k->key, s, k->fits ? T_OK : T_TEXT);
}

static void left_draw(struct cv *v, const struct cdjv_rect *r, const struct left_v *l)        /* the next phrase in so many bars */
{
    char n[12]; int right = r->x + r->w;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG);
    if (!l->on || !l->n) return;
    put_num(n, l->n, 1);
    if (l->next) {                                             /* its name above the IN; far away and narrow: a smaller number */
        int big = r->w - cv_text_w(n, T_KEY) - 3 >= cv_text_w("CHO", T_CHIP) ? T_KEY : T_M;
        cv_text(v, r->x, r->y + 2, phr_label(l->next, T_CHIP, r->w - cv_text_w(n, big) - 3), T_CHIP, phr_color(l->next));
        cv_text(v, r->x, r->y + 17, "IN", T_CHIP, T_DIM);
        cv_text(v, right - cv_text_w(n, big), r->y + 1 + (cv_text_h(T_KEY) - cv_text_h(big)) / 2, n, big, l->n == 1 ? T_WARN : T_TEXT);
        return;
    }
    cv_text(v, r->x, r->y + 1 + cv_text_h(T_KEY) - cv_text_h(T_S), "IN", T_S, T_DIM);
    cv_text(v, right - cv_text_w(n, T_KEY), r->y + 1, n, T_KEY, l->n == 1 ? T_WARN : T_TEXT);
}

/* SINGLE: the deck that is not shown, as an extra. By itself it comes when something has gone wrong there, and while that
 * deck plays its last 30 s; it goes with the reason. */
#define OTHER_NUM R(r->x, r->y, NUM_W, r->h)
static void other_resolve(const struct cdjv_state *s, int d, const struct cdjv_rect *r, struct other_v *v)
{
    const struct cdjv_deck *k = &s->deck[d]; struct time_v t; struct bpm_v b;
    int end = end_of(k), told = says(k);
    if (!(s->extra & CDJV_X_OTHER) && !told && !k->loading && end != END_LIT && end != END_DARK) return;
    v->on = 1; if (k->loading) memcpy(v->title, "LOADING", 8);
    if (told) { copy_text(v->msg, sizeof v->msg, k->msg, sizeof k->msg); v->bad = k->msg_bad != 0; }
    const struct cdjv_rect n = OTHER_NUM; num_resolve(s, k, &n, &v->num);
    if (!k->loaded) return;
    memset(&t, 0, sizeof t); memset(&b, 0, sizeof b);
    time_resolve(s, k, &t); bpm_resolve(k, &b);
    v->play = t.play; v->warn = t.warn; v->master = b.master;
    memcpy(v->t, t.t, sizeof v->t);
    if (b.whole[0]) { size_t n = strlen(b.whole); memcpy(v->bpm, b.whole, n); copy_text(v->bpm + n, sizeof v->bpm - n, b.part, sizeof b.part); }
    v->flac = (uint8_t)cdjv_file_on(s, k);
    int title_w = cdjv_file_title_w(s, k, r->w - NUM_W - 13);
    if (k->have & CDJV_TITLE && k->title && k->title[0] && !cv_fit(v->title, sizeof v->title, k->title, 256, T_S, title_w)) { cv_fit(v->title, sizeof v->title, "TITLE NOT DISPLAYED", 256, T_S, title_w); v->dim = 1; }
}
static void other_draw(struct cv *v, const struct cdjv_rect *r, const struct other_v *o, int d)
{
    const struct cdjv_rect n = OTHER_NUM; int x = r->x + NUM_W + 5, right = r->x + r->w - 8, y = DOWN(T_KEY);
    cv_rect(v, r->x, r->y, r->w, r->h, !o->on ? T_BG : o->warn == END_LIT ? T_END : T_PANEL);
    if (!o->on) return;
    num_draw(v, &n, &o->num, d);
    if (o->msg[0]) msg_draw(v, x - 4, r->y + 5, right - x + 8, 20, o->msg, o->bad);
    else cv_text(v, x, r->y + 8, o->title[0] || o->num.loaded ? o->title : "NO SONG", T_S, o->num.loaded && !o->dim ? T_TEXT : T_DIM);
    if (!o->num.loaded) return;
    cdjv_file_chip(v, right, r->y + 8, 18, o->flac);
    play_draw(v, (o->t[0] ? cv_text(v, x, y, o->t, T_KEY, end_ink(o->warn)) : x) + 10, y + 6, o->play);
    cv_text(v, right - cv_text_w(o->bpm, T_KEY), y, o->bpm, T_KEY, o->master ? T_MASTER : T_TEXT);
}

/* -------------------------------- a frame --------------------------------- */
void cdjv_reset(struct cdjv_canvas *c) { memset(c->priv, 0, sizeof c->priv); for (int i = 0; i < 4; i++) c->peaks[i].shift = 0; c->nrects = 0; }
void cdjv_changed(struct cdjv_canvas *c, struct cdjv_rect r)
{
    if (c->nrects == 1 && c->rect[0].x == 0 && c->rect[0].y == 0 && c->rect[0].w == CDJV_W && c->rect[0].h == CDJV_H) return;
    if (c->nrects < CDJV_MAX_RECTS) { c->rect[c->nrects++] = r; return; }
    c->rect[0] = R(0, 0, CDJV_W, CDJV_H); c->nrects = 1;       /* never lose a changed part: the whole, already drawn canvas is handed on */
}

struct frame { struct cdjv_canvas *c; struct cv v; int full; };
/* the view differs from the last one, or everything is drawn: clip to r and list it */
static int begin(struct frame *f, void *last, const void *now, size_t n, const struct cdjv_rect *r, int force)
{
    if (!r->w || !r->h) { memcpy(last, now, n); return 0; }
    if (!f->full && !force && !memcmp(last, now, n)) return 0;
    memcpy(last, now, n);
    f->v.x0 = r->x; f->v.y0 = r->y; f->v.x1 = r->x + r->w; f->v.y1 = r->y + r->h;
    if (!f->full) cdjv_changed(f->c, *r);
    return 1;
}

int cdjv_draw(const struct cdjv_state *s, struct cdjv_canvas *c)
{
    struct priv *p = (struct priv *)(void *)c->priv;
    struct frame f = { c, { c->px, 0, 0, CDJV_W, CDJV_H, 0 }, 0 };
    struct layout l;
    make_layout(s, &l);
    c->nrects = 0; c->px_new = 0;
    if (!p->valid || memcmp(&l, &p->l, sizeof l)) {
        memset(p, 0, sizeof *p);                                /* another deck can be in the pane now: nothing kept from the last picture */
        f.full = 1; p->valid = 1; memcpy(&p->l, &l, sizeof l);
        int top = l.rows == 2 ? CDJV_DJ_Y : 0, high = (l.rows != 3 ? CDJV_H : CDJV_TOP_H - (l.extra & CDJV_X_LESS ? CDJV_LESS_H : 0)) - top;
        cv_rect(&f.v, 0, top, CDJV_W, high, T_BG);
        if (l.panes == 2 && !l.rows) cv_rect(&f.v, CDJV_W / 2 - 2, 0, 4, l.foot.y - 4, T_EDGE);     /* between the decks */
        c->rect[0] = R(0, top, CDJV_W, high); c->nrects = 1;
    }
    for (int i = 0; i < l.panes; i++) {                         /* pane i shows deck d */
        int d = l.panes == 2 ? i : l.show;
        const struct cdjv_deck *k = &s->deck[d];
        const struct pane *a = &l.p[i];
        struct num_v n; memset(&n, 0, sizeof n); num_resolve(s, k, &a->num, &n); n.active = s->active == d + 1; n.use = l.panes == 1 || s->active == d + 1; n.rests = l.rows && s->active == 2 - d;
        if (begin(&f, &p->num[i], &n, sizeof n, &a->num, 0)) num_draw(&f.v, &a->num, &n, d);
        struct head_v h; memset(&h, 0, sizeof h); head_resolve(s, k, &a->head, &h);
        if (begin(&f, &p->head[i], &h, sizeof h, &a->head, 0)) head_draw(&f.v, &a->head, &h);
        if (CLASSIC(s)) { cls_pane(s, i, d, c, &f.v, &p->classic[i], &p->cols[i], f.full); continue; }
        struct meter_view m; memset(&m, 0, sizeof m); const struct cdjv_rect lying = l.up ? R(0, 0, a->meter.h, 10) : a->meter; if (a->meter.h) meter_resolve(s, d, &lying, &m);
        if (begin(&f, &p->meter[i], &m, sizeof m, &a->meter, 0)) { if (l.up) meter_upright(&f.v, &a->meter, &m, l.now); else meter_draw(&f.v, &a->meter, &m, d); }

        for (int o = 0; o < 2; o++) {
            struct lane_geom g; struct lane_view lv; int redo = 0, deck = o ? 1 - d : d;
            uint16_t *ring = lane_store(c, i, o, a->lane[o].w);
            if (!a->lane[o].h) continue;
            if (l.up) upright_geometry(&g, &a->lane[o], s->playhead_q8, i ? 1 : -1, UP_RAIL); else lane_geometry(&g, &a->lane[o], s->playhead_q8, l.rows > 1 ? 2 : o);
            if (l.rows) g.meet = i ? -1 : 1; else if (a->lane[1].h) g.meet = o ? 1 : -1;
            wave_peaks(&s->deck[deck], &c->peaks[deck]);
            lane_resolve(s, deck, &g, &lv);
            long span = xrr_span_in();
            if (lv.msg != 1 && lv.msg != 2 && lv.msg != 6) redo = lane_ring(s, deck, &g, lv.first, &c->peaks[deck], &p->ring[i][o], ring, &c->px_new);
            xrr_span_out(SP_CNEW, span); span = xrr_span_in();
            if (begin(&f, &p->lane[i][o], &lv, sizeof lv, &a->lane[o], redo)) { (l.up ? upright_lane : lane_draw)(&f.v, &g, &lv, ring); xrr_span_out(SP_CLANE, span); }
        }
        struct ahead_view av, v0 = p->ahead[i]; ahead_resolve(k, &a->ahead, &p->acols[i], &av);
        struct cdjv_rect ar = a->ahead;
        int f0 = v0.pos, f1 = av.pos;
        v0.pos = av.pos;
        if (!f.full && ar.w && !memcmp(&v0, &av, sizeof av) && av.known && f0 >= 0 && f1 >= 0) {        /* only the playhead moved, within a phrase */
            int lo = (f0 < f1 ? f0 : f1) - 2, hi = (f0 < f1 ? f1 : f0) + 4;
            if (lo < 0) lo = 0;
            if (hi > a->ahead.w) hi = a->ahead.w;
            ar.x = (int16_t)(a->ahead.x + lo); ar.w = (int16_t)(hi - lo);
        }
        if (begin(&f, &p->ahead[i], &av, sizeof av, &ar, 0)) ahead_draw(&f.v, &a->ahead, &av, &p->acols[i], d);
        struct left_v le = { av.known, av.known ? av.left : 0, av.real ? av.next : 0 };
        if (begin(&f, &p->left[i], &le, sizeof le, &a->left, 0)) left_draw(&f.v, &a->left, &le);

        struct time_v t, t0 = p->time[i]; memset(&t, 0, sizeof t); time_resolve(s, k, &t);
        struct cdjv_rect r = a->time;
        t0.tenth = t.tenth;
        if (!memcmp(&t0, &t, sizeof t) && !f.full) tenth_rect(&t, &r);                  /* only the last digit differs */
        if (begin(&f, &p->time[i], &t, sizeof t, &r, 0)) time_draw(&f.v, &a->time, &t);

        struct tempo_v te; memset(&te, 0, sizeof te); tempo_resolve(k, &te);
        if (begin(&f, &p->tempo[i], &te, sizeof te, &a->tempo, 0)) tempo_draw(&f.v, &a->tempo, &te);
        struct bpm_v b; memset(&b, 0, sizeof b); bpm_resolve(k, &b);
        if (begin(&f, &p->bpm[i], &b, sizeof b, &a->bpm, 0)) bpm_draw(&f.v, &a->bpm, &b);
        struct key_v kv; memset(&kv, 0, sizeof kv); key_resolve(s, k, &a->key, &kv);
        if (begin(&f, &p->key[i], &kv, sizeof kv, &a->key, 0)) key_draw(&f.v, &a->key, &kv);

        if (!a->over.h) continue;
        struct cdjv_rect cols = l.up ? upright_cols(&a->over) : a->over;        /* w: how many columns the song has */
        struct over_view ov; over_resolve(s, d, &cols, &c->peaks[d], &p->cols[i], &ov);
        r = a->over; if (!f.full) over_moved(&p->over[i], &ov, cols.w, l.up, &r);
        if (!begin(&f, &p->over[i], &ov, sizeof ov, &r, 0)) continue;
        if (l.up) upright_over(&f.v, &a->over, &ov, &p->cols[i], i ? 1 : -1, WAVE_HEARD);
        else over_draw(&f.v, &a->over, &ov, &p->cols[i]);
    }
    struct other_v ot; memset(&ot, 0, sizeof ot);
    if (l.other.h) other_resolve(s, 1 - l.show, &l.other, &ot);
    if (begin(&f, &p->other, &ot, sizeof ot, &l.other, 0)) other_draw(&f.v, &l.other, &ot, 1 - l.show);
    struct foot_view foot; foot_resolve(s, &foot);
    if (begin(&f, &p->foot, &foot, sizeof foot, &l.foot, 0)) foot_draw(&f.v, &l.foot, &foot);
    c->px_drawn = f.v.n;
    return (int)c->nrects;
}
