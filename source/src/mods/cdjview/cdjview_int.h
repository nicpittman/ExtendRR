/* cdjview_int.h -- ExtendRR: CDJ View, shared by the renderer's own files.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#ifndef CDJVIEW_INT_H
#define CDJVIEW_INT_H
#include <stddef.h>
#include <string.h>
#include "cdjview_draw.h"
#include "cdj_parts.h"
#include "../../ui/deckcolor.h"

#define AHEAD_BARS 64                     /* of 5 or 11 columns */
#define AHEAD_PARTS 32                    /* phrases on one page; more are left out */
struct ahead_cols { struct ring_key k; int32_t page; uint16_t turns; uint8_t phrase, h[STRIP_MAX][3], ok[STRIP_MAX]; };       /* page: its first bar; phrase: the bar a phrase of 32 starts on */
struct ahead_view {
    uint8_t on, known, left, n; int16_t pos; uint16_t gen; uint32_t load; int32_t page;       /* pos: the playhead's column; left: bars to the next phrase */
    uint16_t c[3]; uint8_t real, next;     /* real: rekordbox's phrases, not our count of 8; next: the kind of the next one, PHR_END after the last */
    int8_t now; uint8_t nparts, pad[2];    /* now: the part the playhead is in, -1 = none */
    struct { int16_t x, end; uint16_t kind; } part[AHEAD_PARTS];             /* real only: columns x .. end - 1 */
    struct { int16_t x; uint16_t c; } mark[CDJV_MAX_CUES];
    int16_t nticks, tick[AHEAD_PARTS];     /* small edges inside the parts */
};
void ahead_resolve(const struct cdjv_deck *k, const struct cdjv_rect *r, struct ahead_cols *q, struct ahead_view *v);
void ahead_draw(struct cv *v, const struct cdjv_rect *r, const struct ahead_view *a, const struct ahead_cols *q, int d);

/* the sections of a track (cdjview_phrases.c) */
enum { PHR_BAND = 13, PHR_LANE = 4, PHR_END = CDJV_PHR_KINDS };  /* the band's height, on the strip and at the scrolling waveform; what comes after the last phrase */
int      phr_known(const struct cdjv_deck *k);
#define PHR_WORDS(s) ((s)->layout != CDJV_SINGLE)         /* the waveform has the names and says what comes next; in SINGLE the strip does, and one place is enough */
int64_t  phr_page(const struct cdjv_deck *k, int64_t i0, int64_t bar);         /* the first bar of the page of 64 that bar is on */
void     phr_resolve(const struct cdjv_deck *k, int64_t at, int64_t beat, int cols, int w, struct ahead_view *v);         /* at: the page's first beat */
void     phr_draw(struct cv *v, const struct cdjv_rect *r, const struct ahead_view *a);
const char *phr_label(int kind, int font, int width);          /* the longest name of it that fits; "" = none does */
uint16_t phr_color(int kind);
void     phr_bar(struct cv *v, int x, int y, int w, int h, int kind, unsigned light, int up);          /* a section's colour, light 0 .. 256; a BUILD gets lighter towards its end (up: which is at the top) */
int      phr_next(const struct cdjv_deck *k, uint32_t *beat, uint8_t *bars);                  /* the next section's kind, PHR_END after the last; -1 = not known */
void     phr_lane(struct cv *v, const struct lane_geom *g, const struct lane_view *lv);        /* in the scrolling waveform: a line where a section begins, its name behind it */

/* [0] the other deck, [1] the pane's own. beat: of the bar, 0 = not known; run: it plays; off: so many columns this one is ahead */
struct meter_view { uint8_t beat[2], run[2], master[2], bad; int16_t off; char msg[32]; };         /* msg: the player says something about this deck */
void meter_resolve(const struct cdjv_state *s, int d, const struct cdjv_rect *r, struct meter_view *m);
void meter_draw(struct cv *v, const struct cdjv_rect *r, const struct meter_view *m, int d);
void meter_upright(struct cv *v, const struct cdjv_rect *r, const struct meter_view *m, int now);
/* three decks or four: a row for each. hand: the one the hands are on, -1 = none; off: so many columns it is beside the lead; out: it plays out of time */
void msg_draw(struct cv *v, int x, int y, int w, int h, const char *msg, int bad);
void copy_text(char *out, size_t cap, const char *in, size_t n);           /* in: may be full, without a NUL */
struct foot_view {                         /* the quick settings, or the Color FX, the Beat FX, the clocks and a readout */
    struct cdjv_quick quick; uint8_t have, on, rec, late, who, autoplay, color, lent; char cfx[17], name[17], ch[9], value[13], note[28], set[12], rec_t[12];
};
void foot_resolve(const struct cdjv_state *s, struct foot_view *v);
void foot_draw(struct cv *v, const struct cdjv_rect *r, const struct foot_view *f);
int  grid_at(const struct cdjv_deck *k, uint32_t smp, int64_t *beat_q16, uint8_t *in_bar);   /* a place in the beat grid; 0 = not known */

struct xz_layered_col;
#define WHOLE_MARK 0x0003                 /* over_cols.k.c[0]: the columns are the player's own whole song */
int      wave_stock(const struct cdjv_deck *k);                  /* the player's own entries are what is drawn */
enum { WAVE_STOCK = 9 };                  /* xz_layered_data.kind, beside XZ's own: the player's heights and colours */
int      wave_known(const struct cdjv_deck *k);
struct xz_layered_data;
void     wave_painter(const struct cdjv_deck *k, struct xz_layered_data *o);
void     wave_colors(const struct cdjv_deck *k, uint16_t *c);         /* the painter's three */
void     wave_runs(const struct xz_layered_data *d, const struct xz_layered_col *col, int run[4]);              /* where the colours change, from the centre: run[i] .. run[i + 1] has that of row run[i]; run[3] is its height */
int      wave_ink(const struct xz_layered_data *d, const struct xz_layered_col *col, unsigned r);        /* the colour r rows from the centre, or -1; the blue wave has one for each column */
int      wave_heights(const struct xz_layered_data *d, const struct cdjv_peaks *q, uint32_t a, uint32_t b, unsigned ext, struct xz_layered_col *out);        /* as xz_layered_heights, and sooner done */
void     wave_stack(struct cv *v, const struct xz_layered_data *data, int x, int bot, const uint8_t *h, int played);      /* one column, standing on row bot */

int      cue_known(const struct cdjv_deck *k, const struct cdjv_cue *q);
static inline uint16_t deck_color(int d) { return xrr_deck_color(d ? 1 : 0); }

#endif
