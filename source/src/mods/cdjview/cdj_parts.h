/* cdj_parts.h -- ExtendRR: what CDJ View is drawn of: colours, letters, a lane of the waveform, a whole song, the beat meters.
 * Decks 3 and 4 are drawn with the same parts on every screen (deckc/dc_face.c, dc_stock.c, dc_strip.c, dc_unit.c), so they look the same.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef XRR_CDJ_PARTS_H
#define XRR_CDJ_PARTS_H
#include <stddef.h>
#include <string.h>
#include "cdjview_draw.h"
#include "../../ui/deckcolor.h"

/* ------------------------------ look: all of it ------------------------------
 * But the decks' colours: ../../ui/deckcolor.h.
 * The one place for colours and text sizes, so a shared ExtendRR theme can replace this block.
 * The three waveform colours are not here: they come from the same painter as the stacked
 * 3-band view (xz_layered_pixel), so both views always match. */
#define CDJV_RGB(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
#define T_BG      CDJV_RGB(0, 0, 0)
#define T_NAVY    CDJV_RGB(28, 50, 116)          /* the bar behind a title, as on the stock screen (there a little lighter; so grey can be read on it too) */
#define T_PANEL   CDJV_RGB(24, 28, 40)           /* cells not lit, the Beat FX strip */
#define T_LANE    CDJV_RGB(8, 12, 24)            /* behind the waveform; marks go "behind" it by this colour */
#define T_HATCH   CDJV_RGB(40, 44, 56)           /* before the first and after the last sample */
#define T_EDGE    CDJV_RGB(72, 80, 96)
#define T_TEXT    CDJV_RGB(255, 255, 255)
#define T_DIM     CDJV_RGB(152, 164, 184)
#define T_INK     CDJV_RGB(0, 0, 0)              /* text on a filled chip */
#define T_MASTER  CDJV_RGB(255, 184, 40)         /* the tempo master's BPM */
#define T_OK      CDJV_RGB(72, 240, 112)
#define T_WARN    CDJV_RGB(255, 184, 40)
#define T_LOOP    CDJV_RGB(255, 144, 24)
#define T_SLIP    CDJV_RGB(184, 136, 255)
#define T_CUE     CDJV_RGB(255, 160, 32)         /* the CUE point */
#define T_HOT     CDJV_RGB(72, 224, 96)          /* a hot cue whose colour is unknown */
#define T_MEM     CDJV_RGB(255, 72, 64)
#define T_BEAT    CDJV_RGB(150, 160, 178)
#define T_BAR     CDJV_RGB(255, 56, 48)          /* the first beat of a bar: red, as on CDJs and the player's own screen */
#define T_OURS    CDJV_RGB(88, 176, 208)         /* the lines of our own grid: never in the colours of the player's */
#define T_BARLINE CDJV_RGB(56, 64, 88)
#define T_AIR     CDJV_RGB(255, 40, 32)          /* on air: this deck's faders are up */
#define T_END     CDJV_RGB(208, 20, 24)          /* the last seconds of a playing deck: the ground under white text */
#define T_HEAD    CDJV_RGB(255, 255, 255)        /* the playhead */
/* Lettering (cdjview_inter.c): capitals in a small box; small and medium; the key and the other deck's numbers; the big digits and the narrow
 * ones after the point, each a size larger (.. 2) where the row is higher. From T_TINY on only for decks 3 and 4 on the player's own screen (../deckc/dc_stock.c) */
enum { T_CHIP, T_S, T_M, T_KEY, T_BIG, T_LOW, T_BIG2, T_LOW2, T_TINY, T_SONG, T_LIST, T_THIN, T_THIN_LOW, T_THIN_S, T_FONTS };
struct cv_font { uint8_t first, last, cap, gap; const uint8_t *w; const uint16_t *at; const uint8_t *px; const int8_t (*box)[4]; };
/* as ui.h's ui_font: four bits per pixel, only the ink. box: its left edge, its top below the cap line, width, height */
extern const struct cv_font cv_inter[T_FONTS];

/* ------------------------------- drawing ---------------------------------- */
struct cv { uint16_t *px; int x0, y0, x1, y1; uint32_t n; };          /* clip x0..x1-1, y0..y1-1; n = pixels written */
#define CV_GAP '\001'                      /* font code for "characters this font does not have" */
void cv_rect(struct cv *v, int x, int y, int w, int h, uint16_t c);
void cv_behind(struct cv *v, int x, int y, int w, int h, uint16_t c);  /* only over T_LANE */
void cv_frame(struct cv *v, int x, int y, int w, int h, uint16_t c);
void cv_chosen(struct cv *v, int x, int y, int w, int h);        /* the bold black line inside a deck's number: DECK 1/2 stands on it */
void cv_tri(struct cv *v, int x, int y, int half, int h, int dir, uint16_t c);         /* point at x,y; dir 1 = opens down, -1 = up */
int  cv_text(struct cv *v, int x, int y, const char *t, int font, uint16_t c);         /* font codes, y = top of the capitals; -> x after */
int  cv_text_w(const char *t, int font);
int  cv_text_h(int font);                  /* the capitals and digits */
void cv_text_mid(struct cv *v, int x, int y, int w, int h, const char *t, int font, uint16_t c);         /* in the middle of a box */
int  cv_chip(struct cv *v, int x, int y, int h, const char *t, uint16_t c, int filled);      /* -> width; h 0 = measure only */
uint16_t cv_mix(uint16_t a, uint16_t b, unsigned f);                   /* f 0..256: share of b */
/* UTF-8 -> font codes, at most width px in that font; longer text ends in "..". 0 = nothing of it can be shown. */
int  cv_fit(char *out, size_t cap, const char *utf8, size_t max, int font, int width);

/* -------------------------------- pieces ---------------------------------- */
/* How bright a waveform is: the room hears it, only the headphones do, it stands. The first for decks 1 and 2 on their own */
enum { WAVE_HEARD, WAVE_CUED, WAVE_STANDS };
static inline uint16_t wave_shade(uint16_t a, int how)          /* one pixel of it; what is behind it stays, so that marks still go behind */
{
    return how == WAVE_HEARD || a == T_LANE ? a : how == WAVE_CUED ? (uint16_t)((a >> 1 & 0x7bef) + (a >> 3 & 0x18e3)) : (uint16_t)(a >> 1 & 0x7bef);
}
static inline uint16_t wave_mark(uint16_t c, int how) { return how == WAVE_HEARD ? c : cv_mix(T_BG, c, how == WAVE_CUED ? 212 : 198); }        /* its beats and numbers */

#define NO_LETTER (-32768)                 /* lane_mark.lab: a cue without its letter */
#define LANE_RAIL  17                      /* above a lane: the count to the next cue, cue letters, bar numbers */
/* A lane from left to right: rows are rail, gutter, waveform 2*ext-1, gutter. meet: the other deck's lane touches it, 1 below, -1 above,
 * so that the red lines of both are one where the beats are together. Above: then the rail is under the waveform; and what is no
 * beat, the CUE marks, the sections, the playhead's triangle, stands on the other side.
 * up: from bottom to top (cdjview_upright.c). Then x, y is the waveform's left top, w its length, h = 2*ext its width, head the rows from the
 * bottom to "now"; side -1, 1: letters stand to the left, right of it, in a strip rail wide, or with rail 0 over its edge */
struct lane_geom { int x, y, w, h, gut, ext, head, thin, up, side, how, rail, meet, only; };
/* Smooth waveform. A lane is drawn at whole columns, as ever, and then the box of the waveform is mixed with the column beside each: so all that goes with the
 * song goes on by the same part of a column. What has to stay sharp is drawn on it after that. only: 0 = all of it at once, whole columns; else one half */
enum { LANE_GOES = 1, LANE_STANDS = 2 };
static inline int lane_goes(const struct lane_geom *g) { return g->only != LANE_STANDS; }        /* the waveform, beats, loop, slip, lines of cues and sections */
static inline int lane_stands(const struct lane_geom *g) { return g->only != LANE_GOES; }        /* letters, names, numbers, the playhead */
/* what is in the box goes by / 32 of a column (-16 .. 16) further to the left, up: down. The last column on the side it comes from has none beside it and stays */
void cv_slide(struct cv *v, int x, int y, int w, int h, int by, int up);
static inline int lane_top(const struct lane_geom *g) { return g->y + (g->meet < 0 ? 0 : LANE_RAIL); }         /* lying: the first row that is not the rail; there are h - LANE_RAIL of them */
void lane_geometry(struct lane_geom *g, const struct cdjv_rect *r, unsigned playhead_q8, int thin);

#define LANE_FLAGS 24
#define LANE_NUMS  16
#define LANE_PARTS 24
#define LANE_AHEAD 4                       /* 4 8 16 32 */
struct plan_mark { int16_t x; char t[6]; };            /* cdjview_plan.c: Automix's mark, t "" = none */
void plan_place(const struct cdjv_deck *k, int64_t x, int w, struct plan_mark *o);
void plan_lane(struct cv *v, const struct lane_geom *g, const struct plan_mark *m);
void plan_over(struct cv *v, const struct cdjv_rect *r, int top, int h, const struct plan_mark *m);
enum { PLAN_SMALL = 1, PLAN_LINE = 2, PLAN_FLAG = 4 };
void plan_upright(struct cv *v, int x, int w, int y, int side, int top, const struct plan_mark *m, int how);        /* PLAN_LINE, PLAN_FLAG: only that */
struct lane_view {                         /* everything a lane's pixels depend on, besides its ring */
    int32_t first;                         /* absolute track column at the lane's left edge */
    int16_t head, loop_a, loop_b, slip;    /* lane columns; loop_a > loop_b = no loop; slip < 0 = none */
    uint8_t loop_on, nmarks, msg, nnums;   /* msg: 0 none, 1 no track, 2 no position, 3 no waveform, 4 its waveform is read, 5 by ear, 6 a song is on its way,
                                            * 7 its waveform is being made */
    struct { int16_t n, tick[LANE_PARTS], x; uint8_t next, bars, on; } sec;            /* small edges; the next section: its column, its kind and the bars to it; on: names too */
    struct { int16_t x, lab; uint16_t c; uint8_t kind, ch; char name[12]; } mark[LANE_FLAGS];
    struct { int16_t x; uint16_t n; } num[LANE_NUMS];          /* bar numbers */
    struct { uint16_t c; uint8_t kind, ch; char t[8]; } next;  /* the next cue and "bars.beats" to it; t "" = not known */
    uint8_t deck, load; int8_t phase; uint8_t making;         /* phase: cv_slide's, 0 = whole columns; making: with msg 7, 1 .. 99 % */
              /* 1, 2: the thin lane says whose it is; whose LOAD key puts a song here, with msg 1 */
    int16_t nparts; struct { int16_t x, end; uint16_t kind; } part[LANE_PARTS];       /* rekordbox's phrases, if wanted */
    uint8_t ours; uint16_t ours_bpm;       /* our own grid: 0 = none, 1 = not sure, 2 = sure; its BPM x 100 */
    uint8_t far; int8_t slip_off;          /* a bar is narrow: the count to the next cue goes without its word; the slip position is not on the lane: -1 before it, 1 after it */
    int16_t ahead[LANE_AHEAD];             /* lane columns so many beats after the playhead, 0 = none */
    struct plan_mark plan;
    uint8_t beat[CDJV_WIDE_W];             /* per column: 0, 1 beat, 2 first beat of a bar; further out: 2 every 4th, 8th .. bar, 1 those between.
                                            * 3, 4: as 1 and 2, of our own grid */
};
struct ring_key { uint32_t valid, gen, count, norm, zoom; int32_t first; uint32_t end; uint16_t c[3], w, ext, wave, up, how; uint32_t pad; double z, at; };       /* z, at: struct scale's, for a lane; zoom: what else a picture hangs on */
uint32_t lane_tempo(const struct cdjv_deck *k);
float lane_share(const struct cdjv_state *s, int d);           /* cdjv_state.share, with this deck in the lead */
void lane_resolve(const struct cdjv_state *s, int d, const struct lane_geom *g, struct lane_view *v);
int  lane_ring(const struct cdjv_state *s, int d, const struct lane_geom *g, int32_t first, const struct cdjv_peaks *q, struct ring_key *k, uint16_t *ring, uint32_t *painted);   /* -> 1 = pixels on screen change for another reason than scrolling */
/* a pane's two rings, w columns each: its own deck's, then the other's */
_Static_assert(2 * CDJV_LANE_W <= CDJV_WIDE_W, "two panes' rings fit where one wide pane's do");
static inline uint16_t *lane_store(struct cdjv_canvas *c, int pane, int other, int w) { return c->ring + pane * (CDJV_WIDE_W * (CDJV_EXT_MAX + CDJV_THIN_MAX) / 2) + (other ? w * CDJV_EXT_MAX : 0); }
int  lane_ours(char *t, size_t cap, const struct lane_view *lv);         /* "OUR GRID 174.0", with a ? if we are not sure. 0 = there is none */
void lane_draw(struct cv *v, const struct lane_geom *g, const struct lane_view *lv, const uint16_t *ring);
void lane_next(struct cv *v, const struct lane_geom *g, const struct lane_view *lv, int y, int taken[2]);        /* the count to the next cue; taken: the columns it has */
static inline int lane_bare(int msg) { return msg == 1 || msg == 2 || msg == 5 || msg == 6; }        /* nothing but the words */
void lane_says(struct cv *v, int x, int w, int mid, int font, const struct lane_view *lv);        /* lane_view.msg in words, in the middle of a lane */

#define STRIP_MAX 744                     /* the overview and the 64 bars: 320 columns in DOUBLE, 704 in SINGLE; the overview in STACKED; 340 in VERTICAL */
struct over_cols { struct ring_key k; uint8_t h[STRIP_MAX][3], ok[STRIP_MAX]; uint16_t ink[STRIP_MAX][2]; };          /* ink: outer, inner, with stock_whole */
#define OVER_PARTS 64
#define OVER_LOOP  4                       /* columns: both its ends stay beside the playhead, which is in it */
#define OVER_FRAME 32                      /* rows of its box that are not waveform: letters, places, ruler */
struct over_view {
    uint16_t pos, n, wave, gen;            /* pos: 0xffff unknown */
    int16_t now, nparts; struct { int16_t x, end; uint16_t kind; } part[OVER_PARTS];        /* rekordbox's phrases, if wanted; now: the one that plays */
    int16_t loop_a, loop_b;                /* the loop that runs, never shorter than OVER_LOOP; loop_b 0 = none */
    int16_t slip, small;                   /* small: no letters, thin lines, a small mark above. slip: where the song goes on without the loop, the jump or the scratch; -1 = it does not slip */
    uint32_t len_ms;
    struct { int16_t x; uint16_t c, kind; } mark[CDJV_MAX_CUES];
    struct { int16_t x; uint16_t c; } flag[8];                 /* A..H: the box's left edge, -1 = none */
    struct plan_mark plan;
};
void over_resolve(const struct cdjv_state *s, int d, const struct cdjv_rect *r, const struct cdjv_peaks *q, struct over_cols *k, struct over_view *v);
int  over_runs(const struct over_cols *k, int x, int run[4], uint16_t ink[3]);          /* column x from its foot up: rows run[i] .. run[i + 1] in ink[i]. 0 = none */
uint32_t over_minutes(uint32_t len_ms, int w, int least);      /* ms from word to word on a whole song w columns long */
void over_draw(struct cv *v, const struct cdjv_rect *r, const struct over_view *ov, const struct over_cols *k);
/* Cues on a whole song that lies, the same in every layout. x, w: its columns; its peaks: rows top .. bot - 1. over_lines() goes before the playhead: a hot
 * cue's line from top to bottom, dark on both sides, so that the peaks do not swallow it. over_marks() after it: memory cues from above, CUE from below, where
 * foot rows are free, and the letters, each h high from row y */
#define OVER_FLAG_W 14
/* only the playhead went on from a to b: r, the whole song's box, becomes the part between both. n: its columns; up: it stands upright */
void over_moved(const struct over_view *a, const struct over_view *b, int n, int up, struct cdjv_rect *r);
void over_lines(struct cv *v, int x, int top, int bot, const struct over_view *o);
void over_loop(struct cv *v, const struct cdjv_rect *r, int top, int ext, const struct over_view *o);          /* the one that runs: its two ends, a bar over it, the ruler under it */
void over_marks(struct cv *v, int x, int w, int top, int bot, int foot, const struct over_view *o, int y, int h);
int  over_hot(const struct cdjv_state *s, const struct cdjv_deck *k);          /* it has a hot cue, and its letter needs room */

enum { METERS = 4 };
struct meters_view { uint8_t n, beat[METERS], run[METERS], master[METERS], out[METERS]; int8_t hand; int16_t off[METERS]; };
struct meters_out { uint8_t is[METERS], n[METERS]; uint32_t from[METERS]; };          /* from one picture to the next; from: since when it is otherwise */
void meters_resolve(const struct cdjv_deck *const k[], int n, int hand, int step, int w, uint32_t ms, struct meters_out *o, struct meters_view *m);        /* w: how wide the meter is; ms: cdjv_state.ms */
int  meters_draw(struct cv *v, const struct cdjv_rect *r, const struct meters_view *m, const struct meters_view *was);

void loop_text(char *t, size_t cap, uint32_t beats_x32);       /* "LOOP 4", "LOOP 1/2", or "LOOP" */

char *put_num(char *p, uint32_t v, int digits);                /* at least this many digits; -> its end */

void     wave_peaks(const struct cdjv_deck *k, struct cdjv_peaks *q);        /* bring the song in small up to date */

uint16_t cue_color(const struct cdjv_deck *k, const struct cdjv_cue *q);

#endif
