/* cdjview_lane.c -- ExtendRR: CDJ View, the scrolling waveform.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Scrolling. The track is cut into absolute columns: column c covers the waveform entries
 * at + c * z up to at + (c + 1) * z. A column therefore always has the same peak, wherever
 * it is on screen, and the picture does not shimmer. The scale follows the deck's pitch when that is
 * known: a column is then the same playing time on both decks, so two decks at the same tempo have
 * the same beat spacing, whatever their tracks' own tempos. (XZ Mods' play screen gets there by
 * spacing columns by beat; this way needs no grid.)
 *
 * Beats that are together stand together, on the very column. For that a column begins half of one before a bar of the
 * grid (struct scale), and a bar of each deck is a whole number of columns (cdjv_zoom_fill): so every line falls on the middle of
 * a column, and not here on one side of its edge and there on the other. Where the playhead is in its column is the same for both (cdjv_state.share).
 * Nothing is pulled together by it: decks that are apart are drawn as far apart as they are, to half a column.
 *
 * Each deck keeps its visible columns in a ring
 * (column c at c mod the lane's width), upper half only: the lower half is its mirror. A frame paints the
 * few new columns into the ring, copies the ring to the canvas row by row, and draws beats, cues,
 * loop and playhead on top. Those are worked out again for every frame, so an edited grid or cue
 * can't leave old marks behind. An upright lane's ring is turned: a column's pixels lie side by side, as they do on the screen
 * there, so that a frame reads the ring in one go too.
 *
 * The rail above each lane has the count to the next cue on the left, "TO A 3.2 BARS", in "bars.beats" like a
 * count-in (0.1 = it comes on the next beat), and then cue letters and, if wanted, bar numbers, or 4 8 16 32: so many beats from the
 * playhead (cdjv_state.ahead; they stand still, and a letter goes first). A loop that ends before the cue has no count. Letters,
 * names and numbers never overlap: their places are worked out over the whole track, not over the
 * visible part, so nothing jumps while it scrolls.
 */
#include <stdio.h>
#include "cdjview_int.h"
#include "../../abi/rr108.h"
#include "../../platform/stocktext.h"      /* the player's blues */
#include "../wave/wave_look.h"
#include "../../ask/tips.h"
#include "../../core/xrr.h"
XRR_MAY_LACK(xrr_tips_empty);
#include "ui/layered_wave.h"              /* XZ Mods, build/xz (third_party/xz) */

#define FLAG_W 16                          /* a hot cue's letter box */
#define TAB_W  16                          /* the deck number on the thin lane */
#define MAX_BEATS_DRAWN 512
enum { RED_GAP = 20, GREY_GAP = 6 };      /* columns from line to line, at least */
#define NO_LAB    (-0x7fffffff)            /* a cue without its letter: track column, and lane column */

static uint32_t track_end(const struct cdjv_deck *k);
static int whole(const struct cdjv_state *s, const struct cdjv_deck *k) { return s->whole && track_end(k) != 0xffffffffu; }
/* How a deck's time becomes columns. z: waveform entries per column; at: the entry where column 0 begins; by: columns per 1/2940 entry, which is
 * a tenth of a sample and 1/441 ms. In double: a product for each line, where a 64-bit division was, which the player's core has to work out step by step */
struct scale { double z, at, by; };
#define ANCHOR 64                          /* beats: so far from the playhead the columns are counted anew, so that a rounded BPM or a grid that changes its tempo adds up to nothing */
static int bpm_fine(uint32_t v) { return v >= 1000 && v < 100000; }
static int has_grid(const struct cdjv_deck *k) { return k->have & CDJV_GRID && k->beats && k->nbeats >= 2; }
static int moved(const struct cdjv_deck *k) { return k->have & CDJV_PITCH && k->pitch_x100 > -9000 && k->pitch_x100 <= 10000; }
/* The length of a bar in entries, over the whole grid: finer than any BPM of two decimals. one: the grid has one tempo from end to end, and it is the one
 * the player says; if not, the BPM it shows is that of this beat only */
static double bar_of(const struct cdjv_deck *k, int *one)
{
    uint32_t n = k->nbeats - 1; double from = k->beats[0].ms, beat = (k->beats[n].ms - from) / n, now = (double)k->bpm_x100 * beat * (1 / 6000000.0) * 10000 - 10000 - k->pitch_x100;
    *one = k->have & CDJV_BPM && bpm_fine(k->bpm_x100) && now < 50 && now > -50;
    for (uint32_t i = 1; i < 8 && *one; i++) { uint32_t at = (uint32_t)((uint64_t)n * i / 8); double off = k->beats[at].ms - from - beat * at; if (off > 3 || off < -3) *one = 0; }
    return beat * 0.6;
}
uint32_t lane_tempo(const struct cdjv_deck *k)                   /* as heard, x 100: the BPM the player shows, or the song's mean where that changes from beat to beat and all would pump with it */
{
    int one = 1; double bar = has_grid(k) && moved(k) ? bar_of(k, &one) : 0, v = one || bar <= 0 ? 0 : 360.0 / bar * (10000 + k->pitch_x100);
    return v >= 3000 && v <= 30000 ? (uint32_t)(v + 0.5) : k->bpm_x100;
}
static double zoom_of(const struct cdjv_state *s, const struct cdjv_deck *k)
{
    double z = (s->zoom_q8 < 16 ? 16 : s->zoom_q8) / 256.0;
    if (s->bar_px && s->bar_bpm) {                              /* a bar is 240 s / BPM, 150 entries a second, and BPM x 100 */
        int one = 1, own = k->bar_px && moved(k); double bar = own && has_grid(k) ? bar_of(k, &one) : 0;
        if (one && bar > 0) return bar / k->bar_px;             /* .. and on each deck whole columns: its lines are evenly apart. A grid that changes its tempo has no even ones: the scale itself */
        z = one && own ? 3600000.0 / ((double)lane_tempo(k) * k->bar_px) : 3600000.0 / ((double)s->bar_bpm * s->bar_px);
    }
    if (moved(k)) z = z * (10000 + k->pitch_x100) / 10000;
    return z < 1 / 256.0 ? 1 / 256.0 : z;
}
static void scale_of(const struct cdjv_state *s, const struct cdjv_deck *k, int w, struct scale *q)          /* w: columns of the lane */
{
    q->at = 0;
    if (whole(s, k)) { double end = track_end(k); q->z = end < w / 256.0 ? 1 / 256.0 : end / w; q->by = 1 / (2940 * q->z); return; }
    q->z = zoom_of(s, k); q->by = 1 / (2940 * q->z);
    if (!has_grid(k)) return;
    uint32_t lo = 0, hi = k->nbeats, down = 0; double pos = (double)k->pos_smp * 10;
    while (lo < hi) { uint32_t mid = lo + (hi - lo) / 2; if (k->beats[mid].ms * 441.0 <= pos) lo = mid + 1; else hi = mid; }
    while (down < 3 && down + 1 < k->nbeats && k->beats[down].in_bar != 1) down++;       /* the first bar */
    if (k->beats[down].in_bar != 1) down = 0;
    q->at = k->beats[lo > down ? down + (lo - 1 - down) / ANCHOR * ANCHOR : down].ms * 0.15
        - q->z * (k->bar_px & 1 ? 0.375 : k->bar_px & 2 ? 0.25 : 0.5);          /* a beat is a whole number of columns, or a half or a quarter more: none may fall on the edge between two, where half a millisecond decides */
}
#define FAR 0x1fffffff                     /* a column no song has: two of them, and a lane, still fit in 32 bits */
static int32_t whole_part(double c) { if (!(c > -FAR)) return -FAR; if (c > FAR) return FAR; int32_t i = (int32_t)c; return i - (i > c); }
static double place_of(uint32_t smp, const struct scale *q) { return ((double)smp * 10 - q->at * 2940) * q->by; }
static int32_t col_of_smp(uint32_t smp, const struct scale *q) { return whole_part(place_of(smp, q)); }
static int32_t col_of_ms(uint32_t ms, const struct scale *q) { return whole_part((ms * 441.0 - q->at * 2940) * q->by); }
static int runs(const struct cdjv_deck *k) { return k->loaded && k->have & CDJV_PLAY && k->have & CDJV_POS && k->playing; }
float lane_share(const struct cdjv_state *s, int d)
{
    const struct cdjv_deck *k = &s->deck[d]; struct scale q;
    if (!runs(k) || !s->bar_px || whole(s, k)) return 0;
    scale_of(s, k, 1, &q); double c = place_of(k->pos_smp, &q); int32_t in = whole_part(c);
    return in < FAR && in > -FAR ? (float)(in + 0.5 - c) : 0;        /* the column's middle: + 0.5 */
}
/* Waveform: STOCK. The three colours are a mark then, so the rings and pictures of a song know when it was switched. With the
 * player's own entries a column has one height and one colour: h[0], and h[1], h[2] = that colour */
#define BLUE_MARK  0x0001
#define STOCK_MARK 0x0002
int wave_stock(const struct cdjv_deck *k) { return k->blue && k->stock && k->stock_count; }
int wave_known(const struct cdjv_deck *k) { return k->loaded && (k->have & CDJV_WAVE) && (wave_stock(k) || (k->bands && k->band_count && k->band_norm)); }
/* waveform entries in the track, 0xffffffff = unknown */
static uint32_t track_end(const struct cdjv_deck *k)
{
    if (wave_known(k)) return wave_stock(k) ? k->stock_count : k->band_count;
    return k->have & CDJV_TOTAL ? (uint32_t)((uint64_t)k->total_ms * 3 / 20) : 0xffffffffu;
}
int wave_ink(const struct xz_layered_data *d, const struct xz_layered_col *col, unsigned r)
{
    if (wave_look_is(d->colors[0])) return col->valid && r < col->h[0] ? wave_look_ink(wave_look_is(d->colors[0]), col->h, r, d->colors[1]) : -1;
    if (d->colors[0] != BLUE_MARK && d->colors[0] != STOCK_MARK) return xz_layered_pixel(d, col, r);
    if (!col->valid || r >= col->h[0]) return -1;                /* so h[0], all of it, is more than 0 */
    if (d->colors[0] == STOCK_MARK) return col->h[1] << 8 | col->h[2];
    unsigned high = col->h[2] * 20u / col->h[0];
    return rrp_stock_blue[STX_BLUE_LANE][high < 7 ? high : 7];
}
void wave_runs(const struct xz_layered_data *d, const struct xz_layered_col *col, int run[4])
{
    if (wave_look_is(d->colors[0])) { wave_look_runs(wave_look_is(d->colors[0]), col->h, run); return; }
    int one = d->colors[0] == STOCK_MARK;
    run[0] = 0; run[1] = one ? 0 : col->h[2]; run[2] = one ? 0 : col->h[1]; run[3] = col->h[0];
}
void wave_painter(const struct cdjv_deck *k, struct xz_layered_data *o)
{
    memset(o, 0, sizeof *o);
    o->bands = k->bands; o->count = k->band_count; o->normalization = k->band_norm; o->kind = XZ_LAYERED_THREE_BAND;
    if (wave_stock(k)) { o->bands = k->stock; o->count = k->stock_count; o->normalization = WV_TOP; o->kind = WAVE_STOCK; }
    wave_colors(k, o->colors);
}
void wave_colors(const struct cdjv_deck *k, uint16_t *c) { if (k->blue) c[0] = c[1] = c[2] = wave_stock(k) ? STOCK_MARK : BLUE_MARK; else if (k->look > WL_BANDS) { c[0] = (uint16_t)(WL_MARK + k->look); c[1] = c[2] = 0; } else xz_layered_band_colors(c); }

int cue_known(const struct cdjv_deck *k, const struct cdjv_cue *q)
{
    return q->kind == CDJV_CUE_HOT ? (k->have & CDJV_HOT) && q->index < 8 : q->kind == CDJV_CUE_POINT ? (k->have & CDJV_CUE) != 0
         : q->kind == CDJV_CUE_MEMORY && (k->have & CDJV_MEM);
}
uint16_t cue_color(const struct cdjv_deck *k, const struct cdjv_cue *q)
{
    if (q->kind == CDJV_CUE_POINT) return T_CUE;
    if (q->kind == CDJV_CUE_MEMORY) return T_MEM;
    return k->have & CDJV_HOT_COLOR && (q->rgb[0] | q->rgb[1] | q->rgb[2]) ? CDJV_RGB(q->rgb[0], q->rgb[1], q->rgb[2]) : T_HOT;
}

/* --------------------------------- lane ----------------------------------- */
void lane_geometry(struct lane_geom *g, const struct cdjv_rect *r, unsigned playhead_q8, int thin)
{
    int most = thin == 1 ? CDJV_THIN_MAX : CDJV_EXT_MAX;       /* thin: 1 the other deck's, 2 its own in a low place: narrow edges, all else is there */
    *g = (struct lane_geom){ .x = r->x, .y = r->y, .w = r->w, .h = r->h, .thin = thin };
    g->gut = thin ? 6 : 9;
    g->ext = (g->h - LANE_RAIL - 2 * g->gut + 1) / 2;
    if (g->ext > most) g->ext = most;
    g->gut = (g->h - LANE_RAIL - (2 * g->ext - 1)) / 2;
    g->head = (int)((unsigned)(g->w - 1) * (playhead_q8 > 256 ? 256 : playhead_q8) / 256);
}

/* the nearest known cue ahead, and how far it is. Needs the position inside the grid, else no number. Behind the end of the loop that
 * runs there is none either: the song does not get there, and the count would go round and round */
static int loop_runs(const struct cdjv_deck *k) { return k->have & CDJV_LOOP && k->loop_active && k->have & CDJV_LOOP_PTS && k->loop_in_smp < k->loop_out_smp; }
static void next_cue(const struct cdjv_deck *k, struct lane_view *v)
{
    const struct cdjv_cue *q = NULL; int64_t b0, b1; uint8_t bar;
    for (uint32_t i = 0; k->cues && i < k->ncues && i < CDJV_MAX_CUES; i++)
        if (cue_known(k, &k->cues[i]) && k->cues[i].smp > k->pos_smp && (!q || k->cues[i].smp < q->smp)) q = &k->cues[i];
    if (!q || (loop_runs(k) && k->pos_smp < k->loop_out_smp && q->smp >= k->loop_out_smp) || !grid_at(k, k->pos_smp, &b0, &bar) || !grid_at(k, q->smp, &b1, &bar)) return;
    int64_t beats = (b1 - b0 + 65535 - 655) >> 16;              /* a started beat counts; 1/100 beat for cues set just off the grid */
    if (beats < 0 || beats > 3999) return;
    char *p = put_num(v->next.t, (uint32_t)beats / 4, 1); *p++ = '.'; put_num(p, (uint32_t)beats % 4, 1);
    v->next.kind = q->kind; v->next.ch = (uint8_t)('A' + (q->index & 7)); v->next.c = cue_color(k, q);
}
/* 4 8 16 32: so many beats from the playhead. They stand still while the waveform goes by, so they come from the grid's mean, not from
 * its whole milliseconds; only where the song has another tempo than its mean they are measured there. beat: columns of the mean one */
static void beats_ahead(const struct cdjv_deck *k, const struct lane_geom *g, const struct scale *q, double beat, struct lane_view *v)
{
    int64_t b; uint8_t bar; int last = 14;
    if (!grid_at(k, k->pos_smp, &b, &bar)) return;
    uint32_t i = b < 0 ? 0 : (uint32_t)(b >> 16);
    for (int n = 0; n < LANE_AHEAD; n++) {
        uint32_t many = 4u << n; double x = beat * many;
        if (i + many < k->nbeats) { double here = ((double)k->beats[i + many].ms - k->beats[i].ms) * 441 * q->by; if (here > x + 1.5 || here < x - 1.5) x = here; }
        if (!(x < g->w - g->head - 12)) return;
        if (x < last) continue;                                 /* far out they would touch */
        v->ahead[n] = (int16_t)(g->head + (int)(x + 0.5)); last = (int)x + 24;
    }
}

/* our own grid: even lines, no numbers and nothing counted from them. Bars only where the 1 is known, and a tempo that is easy to compare with a counter's */
static void our_grid(const struct cdjv_deck *k, const struct scale *q, int w, struct lane_view *v)
{
    const struct cdjv_ours *o = &k->ours; const double beat = o->beat * 441 * q->by;
    const double first = (o->first * 441 - q->at * 2940) * q->by, end = ((double)o->end * 441 - q->at * 2940) * q->by;
    const int bars = o->one >= 0 && beat * 4 >= RED_GAP;
    if (!(o->beat > 100) || !(beat > 0)) return;
    v->ours = (uint8_t)(o->sure ? 2 : 1); v->ours_bpm = (uint16_t)(6000000 / o->beat + .5);
    if (beat < 8 && !bars) return;
    double i = (v->first - first) / beat; i = i < 0 ? 0 : (double)(int64_t)i;
    for (double at = first + i * beat; at < v->first + w && at < end; at = first + ++i * beat) {
        const int32_t c = whole_part(at) - v->first; const int one = o->one >= 0 && (((int64_t)i - o->one) & 3) == 0;
        if (c >= 0 && c < w && (one || beat >= 8)) v->beat[c] = one && bars ? 4 : 3;
    }
}
int lane_ours(char *t, size_t cap, const struct lane_view *lv)
{
    if (lv->ours) snprintf(t, cap, "OUR GRID%s %u.%u", lv->ours == 1 ? "?" : "", (lv->ours_bpm + 5u) / 100, (lv->ours_bpm + 5u) / 10 % 10);
    return lv->ours;
}
void lane_resolve(const struct cdjv_state *s, int d, const struct lane_geom *g, struct lane_view *v)
{
    const struct cdjv_deck *k = &s->deck[d];
    struct scale at_, *zoom = &at_;
    memset(v, 0, sizeof *v);
    v->head = (int16_t)g->head; v->loop_a = 1; v->slip = -1; v->deck = g->thin == 1 ? (uint8_t)(d + 1) : 0;
    if (!k->loaded) { v->msg = k->loading ? 6 : 1; v->load = k->loading ? 0 : k->third ? (uint8_t)(2 + k->third) : (uint8_t)(d + 1); return; }
    if (!(k->have & CDJV_POS)) { v->msg = 2; return; }
    if (k->hide > 1) { v->msg = 5; return; }
    if (!wave_known(k)) { v->msg = k->making ? 7 : k->have & CDJV_WAVE_SOON ? 4 : 3; v->making = k->making; }
    scale_of(s, k, g->w, zoom);
    if (k->smooth && runs(k) && !whole(s, k)) {                 /* the middle of a column is the picture at whole ones: at most half of one away, so no share */
        const double at = (k->pos_fine * 10 - zoom->at * 2940) * zoom->by; const int32_t in = whole_part(at);
        v->first = in - g->head; if (in < FAR && in > -FAR) v->phase = (int8_t)whole_part((at - in - 0.5) * 32 + 0.5);
    } else
    v->first = whole_part(place_of(k->pos_smp, zoom) + (runs(k) && s->bar_px && !whole(s, k) && k->bar_px == s->share_px ? s->share : 0)) - g->head;
    if (whole(s, k)) { int32_t at = v->first + g->head; v->first = 0; v->head = (int16_t)(at < g->w ? at : g->w - 1); }       /* the song stands, the playhead goes */
    int32_t last = v->first + g->w;                             /* one past the right edge */
    plan_place(k, (int64_t)col_of_smp(k->plan_smp, zoom) - v->first, g->w, &v->plan);
    struct { int32_t c; uint32_t n; } bar[LANE_NUMS]; int nbar = 0;
    next_cue(k, v);

    if (k->have & CDJV_GRID && k->beats && k->nbeats >= 2) {
        uint32_t n = k->nbeats, lo = 0, hi = n, span = k->beats[n - 1].ms - k->beats[0].ms;
        double beat = (double)span * 441 * zoom->by / (n - 1); if (beat > 0xffffff) beat = 0xffffff;       /* columns, over the whole track: no flicker while scrolling */
        uint32_t px = (uint32_t)(beat + 0.01), bar4 = (uint32_t)(beat * 16 + 0.1);        /* .. of a bar x 4. Both a hair up: decks in time never fall on the two sides of a limit below */
        /* Lines that stand too close say nothing. Beats and bars; bars; further out a red line every 4th, 8th .. bar with a small
         * grey one between. All these are powers of two, and the bars are counted from the first one, as their numbers are */
        uint32_t red = 1, grey = 0, every = 1, count = 0, drawn = 0;            /* bars from red to red, grey to grey (0 = none), number to number: 1 5 9 13 */
        int all = px >= 8, bars = bar4 > 0, nums = s->extra & CDJV_X_BARS && !s->ahead;
        if (bars && bar4 < 4 * RED_GAP) { for (red = 4; red * bar4 < 4 * RED_GAP; red *= 2) { } grey = red == 4 ? 1 : red / 2; if (grey * bar4 < 4 * GREY_GAP) grey = 0; }
        while (bars && every * bar4 < 4u * (g->up ? 24 : 64)) every *= 2;       /* upright they stand one above the other */
        v->far = bars && !all; if (s->ahead && g->thin != 1 && !whole(s, k)) beats_ahead(k, g, zoom, beat, v);
        while (lo < hi) { uint32_t mid = lo + (hi - lo) / 2; if (col_of_ms(k->beats[mid].ms, zoom) < v->first) lo = mid + 1; else hi = mid; }
        for (uint32_t i = 0; (red > 1 || nums) && i < lo; i++) count += k->beats[i].in_bar == 1;
        for (uint32_t i = lo; bars && i < n && drawn < MAX_BEATS_DRAWN; i++) {
            int one = k->beats[i].in_bar == 1; uint32_t b = count;              /* b: bars before this one */
            count += (uint32_t)one;
            if (one ? b & (red - 1) && (!grey || b & (grey - 1)) && (!nums || b & (every - 1)) : !all) continue;
            int32_t c = col_of_ms(k->beats[i].ms, zoom); drawn++;
            if (c >= last) break;
            if (c < v->first) continue;
            uint8_t *to = &v->beat[c - v->first];
            if (one && !(b & (red - 1))) *to = 2; else if (!*to && (!one || (grey && !(b & (grey - 1))))) *to = 1;
            if (one && nums && !(b & (every - 1)) && nbar < LANE_NUMS) { bar[nbar].c = c; bar[nbar++].n = b + 1; }
        }
        int parts = s->extra & CDJV_X_SECTIONS && phr_known(k) && g->thin != 1;          /* the thin one is there for its beats */
        for (uint32_t i = 0; parts && i < k->nphrases && v->nparts < LANE_PARTS; i++) {
            uint32_t a = k->phrases[i].beat, z = i + 1 < k->nphrases ? k->phrases[i + 1].beat : k->phrase_end;
            if (a >= n) break;
            if (z < lo) continue;                               /* over before the first beat here */
            int32_t x = col_of_ms(k->beats[a].ms, zoom) - v->first, end = (z < n ? col_of_ms(k->beats[z].ms, zoom) : col_of_ms(k->beats[n - 1].ms, zoom)) - v->first;
            if (x >= g->w) break;
            if (end <= 0 || end <= x) continue;
            v->part[v->nparts].x = (int16_t)(x < -8 ? -8 : x); v->part[v->nparts].end = (int16_t)(end > g->w + 8 ? g->w + 8 : end); v->part[v->nparts++].kind = k->phrases[i].kind;
        }
        if (parts) {
            for (uint32_t i = 0; i < k->nticks && v->sec.n < LANE_PARTS; i++) {
                uint32_t a = k->phrases[k->nphrases + i].beat; int32_t x = a < n ? col_of_ms(k->beats[a].ms, zoom) - v->first : -1;
                if (x > 0 && x < g->w) v->sec.tick[v->sec.n++] = (int16_t)x;
            }
            uint32_t at; int kind = PHR_WORDS(s) ? phr_next(k, &at, &v->sec.bars) : -1; int32_t x = kind >= 0 && at < n ? col_of_ms(k->beats[at].ms, zoom) - v->first : g->w;
            if (kind >= 0) { v->sec.next = (uint8_t)(kind + 1); v->sec.x = (int16_t)(x > g->w ? g->w : x); }
            v->sec.on = PHR_WORDS(s);
        }
    }
    else our_grid(k, zoom, g->w, v);
    if (k->have & CDJV_LOOP_PTS && k->loop_in_smp < k->loop_out_smp) {
        int32_t a = col_of_smp(k->loop_in_smp, zoom) - v->first, b = col_of_smp(k->loop_out_smp, zoom) - v->first;
        if (a < g->w && b >= 0) {
            v->loop_a = (int16_t)(a < -8 ? -8 : a); v->loop_b = (int16_t)(b > g->w + 8 ? g->w + 8 : b);
            v->loop_on = k->have & CDJV_LOOP && k->loop_active;
        }
    }
    if (k->have & CDJV_SLIP && k->slipping) {
        int32_t c = col_of_smp(k->slip_smp, zoom) - v->first;
        if (c >= 0 && c < g->w) v->slip = (int16_t)c; else v->slip_off = c < 0 ? -1 : 1;
    }
    /* Hot cue letters would cover each other when cues are close: each letter moves right until it
     * is free. Worked out over the whole track, not the visible part, so letters never jump while
     * scrolling. A letter pushed more than six boxes away is left out; its line stays. */
    struct { int32_t col, lab, end; uint32_t i; char name[12]; } q[CDJV_MAX_CUES];
    uint32_t n = 0, total = !k->cues ? 0 : k->ncues > CDJV_MAX_CUES ? CDJV_MAX_CUES : k->ncues;
    for (uint32_t i = 0; i < total; i++) {
        if (!cue_known(k, &k->cues[i])) continue;
        int32_t c = col_of_smp(k->cues[i].smp, zoom); uint32_t j = n++;
        while (j && (q[j - 1].col > c || (q[j - 1].col == c && k->cues[q[j - 1].i].index > k->cues[i].index))) { q[j] = q[j - 1]; j--; }
        q[j].col = c; q[j].i = i;
    }
    int32_t next = NO_LAB;
    for (uint32_t j = 0; j < n; j++) {
        const struct cdjv_cue *u = &k->cues[q[j].i];
        q[j].lab = q[j].col;
        if (u->kind != CDJV_CUE_HOT) continue;
        int32_t at = q[j].col > next ? q[j].col : next;
        if (at - q[j].col > 6 * FLAG_W) at = NO_LAB; else next = at + FLAG_W + 1;
        q[j].lab = at;
    }
    int32_t room = 2 * FAR;                                     /* the next letter to the right */
    for (uint32_t j = n; j-- > 0;) {
        const struct cdjv_cue *u = &k->cues[q[j].i];
        char name[12] = "";
        memset(q[j].name, 0, sizeof q[j].name);
        if (u->kind != CDJV_CUE_HOT || q[j].lab == NO_LAB) { q[j].end = NO_LAB; continue; }
        q[j].end = q[j].lab + FLAG_W;
        int32_t gap = room - q[j].end - 8;
        room = q[j].lab;
        if (g->thin == 1 || g->up || !(k->have & CDJV_HOT_NAME) || gap < 34) continue;
        if (!cv_fit(name, sizeof name, u->name, sizeof u->name, T_S, gap > 130 ? 130 : gap)) name[0] = 0;
        if (name[0]) q[j].end += 4 + cv_text_w(name, T_S);
        memcpy(q[j].name, name, sizeof name);
    }
    int32_t free = -0x7fffffff;                                 /* where the number before it ends */
    for (int i = 0; i < nbar; i++) {                            /* a number moves right past letters and names, or is left out: far out sooner, there it would name another bar */
        char t[12]; put_num(t, bar[i].n, 1);
        int32_t gap = g->up ? 2 : 4, x = bar[i].c + (g->up ? 0 : gap), w = g->up ? FLAG_W : cv_text_w(t, T_S);        /* upright: "right" is up */
        for (uint32_t j = 0; j < n; j++) if (q[j].end != NO_LAB && x < q[j].end + gap && x + w + gap > q[j].lab) x = q[j].end + gap;
        if (x - bar[i].c > (v->far ? 14 : 40) || bar[i].n > 9999 || x < free) continue;
        free = x + w + gap;
        v->num[v->nnums].x = (int16_t)(x - v->first); v->num[v->nnums++].n = (uint16_t)bar[i].n;
    }
    for (uint32_t j = 0; j < n && v->nmarks < LANE_FLAGS; j++) {
        const struct cdjv_cue *u = &k->cues[q[j].i];
        int32_t right = q[j].end == NO_LAB ? q[j].col : q[j].end;
        if (right < v->first - 8 || q[j].col < v->first - 8 * FLAG_W || q[j].col >= last + 8) continue;
        int m = v->nmarks++;
        v->mark[m].x = (int16_t)(q[j].col - v->first);
        v->mark[m].lab = q[j].lab == NO_LAB ? NO_LETTER : (int16_t)(q[j].lab - v->first);
        if (q[j].end != NO_LAB) memcpy(v->mark[m].name, q[j].name, sizeof q[j].name);
        v->mark[m].c = cue_color(k, u); v->mark[m].kind = u->kind; v->mark[m].ch = (uint8_t)('A' + (u->index & 7));
    }
}

/* Bring the ring up to date for the lane starting at column first. */
int lane_ring(const struct cdjv_state *s, int d, const struct lane_geom *g, int32_t first, const struct cdjv_peaks *small, struct ring_key *k, uint16_t *ring, uint32_t *painted)
{
    const struct cdjv_deck *dk = &s->deck[d];
    struct xz_layered_data data;
    struct ring_key now; struct scale q;
    scale_of(s, dk, g->w, &q);
    wave_painter(dk, &data); wave_look_tall(data.colors, g->ext);
    memset(&now, 0, sizeof now);
    now.valid = 1; now.gen = dk->load_gen; now.z = q.z; now.at = q.at; now.end = track_end(dk); now.w = (uint16_t)g->w; now.ext = (uint16_t)g->ext; now.up = (uint16_t)g->up; now.how = (uint16_t)g->how;
    if (wave_known(dk)) { now.wave = 1; now.count = data.count; now.norm = data.normalization; memcpy(now.c, data.colors, sizeof now.c); }
    int32_t a = first, b = first + g->w, old = k->first;
    now.first = old;
    int same = !memcmp(&now, k, sizeof now);
    now.first = first;
    *k = now;
    if (same) {
        int64_t by = (int64_t)first - old;
        if (!by) return 0;
        if (by > 0 && by < g->w) a = old + g->w;
        else if (by < 0 && -by < g->w) b = old;
    }
    int step = g->up ? 1 : g->w, turn = g->up ? g->ext : 1;     /* to the next pixel from the centre outwards; to the next column */
    int32_t e1 = whole_part(q.at + a * q.z);
    for (int32_t c = a; c < b; c++) {
        uint16_t *p = ring + (c % g->w + g->w) % g->w * turn;
        int32_t e0 = e1; e1 = whole_part(q.at + (c + 1.0) * q.z);
        struct xz_layered_col col = { { 0, 0, 0 }, 0 };
        int out = e1 < (e0 < 0) || (uint32_t)(e0 < 0 ? 0 : e0) >= now.end;
        if (e0 < 0) e0 = 0;
        if (!out && now.wave) wave_heights(&data, small, (uint32_t)e0, (uint32_t)e1 > now.count ? now.count : (uint32_t)e1, (unsigned)g->ext, &col);
        int r = 0;                                              /* rows above the centre */
        if (out) for (; r < g->ext; r++, p += step) *p = wave_shade(((c + r) & 7) < 2 ? T_HATCH : T_BG, g->how);
        int run[4]; wave_runs(&data, &col, run);
        for (int i = 1; i < 4 && col.valid; i++) {              /* from the core outwards, a run of each colour */
            int end = run[i] < g->ext ? run[i] : g->ext;
            if (r >= end) continue;
            uint16_t ink = wave_shade((uint16_t)wave_ink(&data, &col, (unsigned)r), g->how);
            for (; r < end; r++, p += step) *p = ink;
        }
        if (!out && !now.wave) { *p = wave_shade(T_EDGE, g->how); p += step; r++; }
        for (; r < g->ext; r++, p += step) *p = T_LANE;
    }
    *painted += (uint32_t)((b - a) * g->ext);
    return !same;
}

/* The count to the next cue, "TO A 3.2 BARS": left of the playhead, or at the right end when there is no room. Words, no box: a box with
 * a letter stands at its cue's own place and nowhere else, and while one goes through here the count gives way.
 * Numbers and names that would touch it are left out: taken[] is its place. */
void lane_next(struct cv *v, const struct lane_geom *g, const struct lane_view *lv, int y, int taken[2])          /* y: the boxes' top */
{
    enum { TO = 32, LET = 18 };
    int tab = lv->deck ? TAB_W + 2 : 0, w = TO + LET + cv_text_w(lv->next.t, T_S), room = lv->head - 6 - tab, bars = !lv->far && room >= w + 52;
    taken[0] = g->x; taken[1] = g->x + tab;
    if (!lv->next.t[0]) return;
    int left = room >= w, x = g->x + (left ? tab : g->w - w);
    for (int i = 0; i < lv->nmarks; i++) {
        int lx = g->x + lv->mark[i].lab, from = lx + FLAG_W + 4;
        if (lv->mark[i].kind != CDJV_CUE_HOT || lv->mark[i].lab == NO_LETTER || from <= x) continue;
        if (lx < x + w + 4) return;
        if (lx < x + w + 56) bars = 0;                          /* first without its last word */
    }
    if (bars) w += 52;
    char t[2] = { (char)lv->next.ch, 0 };
    if (left) taken[1] = x + w + 8; else { if (tab) cv_rect(v, g->x, y, tab, LANE_RAIL, T_BG); taken[0] = x - 8; taken[1] = x + w; }
    cv_text(v, x, y + 1, "TO", T_S, T_DIM); x += TO;
    if (lv->next.kind == CDJV_CUE_HOT) cv_text(v, x, y + 1, t, T_S, lv->next.c); else cv_tri(v, x + 6, y + 13, 6, 10, -1, lv->next.c);
    x = cv_text(v, x + LET, y + 1, lv->next.t, T_S, T_TEXT);
    if (bars) cv_text(v, x + 6, y + 1, "BARS", T_S, T_DIM);
}

static const char *const MSG[] = { "", "NO SONG", "NO POSITION", "NO WAVEFORM DATA", "LOADING WAVEFORM", "BY EAR", "LOADING", "MAKING WAVEFORM" };
void lane_says(struct cv *v, int x, int w, int mid, int font, const struct lane_view *lv)
{
    static const char *const HOW[] = { "", "BROWSE, THEN LOAD 1", "BROWSE, THEN LOAD 2", "BROWSE, THEN SHIFT + LOAD 1", "BROWSE, THEN SHIFT + LOAD 2" };
    const char *how = HOW[lv->load > 4 ? 0 : lv->load]; const int low = font == T_M && v->y1 - mid < cv_text_h(T_M) / 2 + 9 + cv_text_h(T_S);
    int msg = lv->msg, all = x, room = w; char part[24]; const char *say = MSG[msg];
    if (msg == 7) { snprintf(part, sizeof part, "%s %u%%", MSG[7], lv->making); say = part; }
    if (low && v->y1 - v->y0 < 60) mid = (v->y0 + v->y1) / 2;    /* and in the middle of all there is: a neighbour's line may take the last rows */
    if (*how && low) {                            /* a low lane, with four decks: one row, or the second one is cut off */
        char t[48]; snprintf(t, sizeof t, "%s: %s", MSG[msg], how);
        if (cv_text_w(t, T_S) <= w) { cv_text(v, x + (w - cv_text_w(t, T_S)) / 2, mid - cv_text_h(T_S) / 2, t, T_S, T_DIM); return; }
    }
    if (low && v->y1 - mid < cv_text_h(T_M) - cv_text_h(T_M) / 2) font = T_S;
    if (cv_text_w(say, font) > w) font = cv_text_w(say, T_S) > w ? T_CHIP : T_S;
    int tw = cv_text_w(say, font), h = cv_text_h(font), y = mid - h / 2;
    x += (w - tw) / 2;
    if (msg >= 3 && msg != 6) cv_rect(v, x - 10, y - 5, tw + 20, h + 10, T_BG);
    if (lv->load && font == T_M) {                              /* and how to get one, where there is room for a second row */
        if (cv_text_w(how, T_S) > room) how += sizeof "BROWSE, THEN " - 1;
        const int f = cv_text_w(how, T_S) > room ? T_CHIP : T_S;          /* a narrow column with four decks */
        y -= 11; cv_text(v, all + (room - cv_text_w(how, f)) / 2, y + h + 8, how, f, T_DIM);
    }
    cv_text(v, x, y, say, font, T_DIM);
}
static void lane_part(struct cv *v, const struct lane_geom *g, const struct lane_view *lv, const uint16_t *ring)          /* g->only */
{
    const int goes = lane_goes(g), stands = lane_stands(g);
    int lt = lane_top(g), lb = lt + g->h - LANE_RAIL;            /* waveform and gutters: rows lt .. lb-1 */
    int wt = lt + g->gut, wh = 2 * g->ext - 1, wb = wt + wh, mid = wt + g->ext - 1;       /* waveform rows wt .. wb-1 */
    int under = g->meet < 0, box = under ? lb + 1 : g->y;       /* the rail's letters: 16 rows from here */
    if (goes) {
        cv_rect(v, g->x, under ? lb : g->y, g->w, LANE_RAIL, T_BG);
        cv_rect(v, g->x, lt, g->w, g->gut, T_LANE);
        cv_rect(v, g->x, wb, g->w, lb - wb, T_LANE);
    }
    if (lane_bare(lv->msg)) cv_rect(v, g->x, wt, g->w, wh, T_LANE);
    else {
        int at = (lv->first % g->w + g->w) % g->w, n1 = g->w - at;
        for (int r = 0; r < g->ext && goes; r++) {
            const uint16_t *src = ring + r * g->w;
            uint16_t *up = v->px + (mid - r) * CDJV_W + g->x;
            memcpy(up, src + at, (size_t)n1 * 2);
            memcpy(up + n1, src, (size_t)at * 2);
            if (r) memcpy(v->px + (mid + r) * CDJV_W + g->x, up, (size_t)g->w * 2);
        }
        if (goes) v->n += (uint32_t)(g->w * wh);
        if (goes && lv->loop_a <= lv->loop_b) {
            uint16_t c = lv->loop_on ? T_LOOP : T_EDGE;
            int x = g->x + lv->loop_a, w = lv->loop_b - lv->loop_a, t = g->thin ? 2 : 4;
            if (lv->loop_on) cv_behind(v, x, lt, w, lb - lt, cv_mix(T_LANE, T_LOOP, 72));
            cv_rect(v, x, lt, w, t, c); cv_rect(v, x, lb - t, w, t, c);
            cv_rect(v, x - 1, lt, 3, lb - lt, c); cv_rect(v, x + w - 1, lt, 3, lb - lt, c);
        }
        for (int i = 0; i < g->w && goes; i++) {
            if (!lv->beat[i]) continue;
            const int ours = lv->beat[i] > 2;
            const uint16_t c = ours ? cv_mix(T_LANE, T_OURS, lv->ours == 2 ? 256 : 150) : lv->beat[i] == 2 ? T_BAR : T_BEAT;
            int bar = !(lv->beat[i] & 1), x = g->x + i, h = bar ? g->gut : g->gut - 3, m = g->meet ? h + 4 : h;      /* a little longer where the other deck's stand right against them */
            if (bar) cv_behind(v, x, wt, 1, wh, T_BARLINE);
            cv_rect(v, x - bar, lt, 2 + bar, under ? m : h, c);
            cv_rect(v, x - bar, lb - (g->meet > 0 ? m : h), 2 + bar, g->meet > 0 ? m : h, c);
        }
        int taken[2] = { 0, 0 }; if (stands) lane_next(v, g, lv, box, taken);
        char own[24];
        if (stands && lane_ours(own, sizeof own, lv)) {         /* whose grid this is, at the right end of the rail, unless a letter stands there */
            const int tw = cv_text_w(own, T_S), x = g->x + g->w - tw - 4; int free = x > g->x + 40;
            for (int j = 0; j < lv->nmarks && free; j++) {
                if (lv->mark[j].kind != CDJV_CUE_HOT || lv->mark[j].lab == NO_LETTER) continue;
                free = g->x + lv->mark[j].lab + FLAG_W + 8 + cv_text_w(lv->mark[j].name, T_S) < x;
            }
            if (free) cv_text(v, x, box + 1, own, T_S, T_OURS);
        }
        for (int i = 0; i < lv->nnums && stands; i++) {
            char t[12]; put_num(t, lv->num[i].n, 1);
            int x = g->x + lv->num[i].x;
            if (x >= taken[1] || x + cv_text_w(t, T_S) <= taken[0]) cv_text(v, x, box + 1, t, T_S, T_DIM);
        }
        for (int i = 0; i < LANE_AHEAD && stands; i++) {        /* they stand still: a letter that comes by goes first */
            char t[4]; put_num(t, 4u << i, 1); int w = cv_text_w(t, T_S), x = g->x + lv->ahead[i] - w / 2, free = lv->ahead[i] && (x >= taken[1] || x + w <= taken[0]);
            for (int j = 0; j < lv->nmarks && free; j++) { int l = g->x + lv->mark[j].lab; if (lv->mark[j].lab != NO_LETTER && lv->mark[j].kind == CDJV_CUE_HOT) free = x > l + FLAG_W + 8 + cv_text_w(lv->mark[j].name, T_S) || x + w + 4 < l; }
            if (free) cv_text(v, x, box + 1, t, T_S, T_DIM);
        }
        phr_lane(v, g, lv);
        if (goes && lv->slip >= 0) for (int y = lt; y < lb; y += 10) cv_rect(v, g->x + lv->slip - 1, y, 3, 6, T_SLIP);
        if (stands && lv->slip_off) {                           /* it goes on beyond the edge: an arrow there */
            int half = g->thin == 1 ? 5 : 9, tip = lv->slip_off < 0 ? g->x + 3 : g->x + g->w - 4;
            for (int i = -3; i <= half; i++) { int h = i + 3 > half + 2 ? half + 2 : i + 3; cv_rect(v, tip - i * lv->slip_off, mid - h, 1, 2 * h + 1, T_BG); if (i >= 0 && i < half) cv_rect(v, tip - i * lv->slip_off, mid - i, 1, 2 * i + 1, T_SLIP); }
        }
        for (int i = lv->nmarks; i-- > 0;) {                    /* the first of two cues in one place stays readable */
            int x = g->x + lv->mark[i].x; uint16_t c = lv->mark[i].c;
            if (lv->mark[i].kind != CDJV_CUE_HOT) {
                if (!goes) continue;
                if (g->meet > 0) cv_tri(v, x, wt, g->thin ? 6 : 8, g->gut + 1, -1, c); else cv_tri(v, x, lb - g->gut - 1, g->thin ? 6 : 8, g->gut + 1, 1, c);      /* CUE and memory cues point up from below, or down from above */
                continue;
            }
            if (goes) cv_rect(v, x, lt, 2, lb - lt, c);
            if (!stands || lv->mark[i].lab == NO_LETTER) continue;
            int lx = g->x + lv->mark[i].lab; char t[2] = { (char)lv->mark[i].ch, 0 };
            cv_rect(v, x, under ? lb : lt - 2, lx - x + 2, 2, c);            /* ties a moved letter to its line */
            cv_rect(v, lx, box, FLAG_W, 16, c);
            cv_text_mid(v, lx, box, FLAG_W, 16, t, T_S, T_INK);
            if (lx + FLAG_W + 4 >= taken[1] || lx + FLAG_W + 4 + cv_text_w(lv->mark[i].name, T_S) <= taken[0]) cv_text(v, lx + FLAG_W + 4, box + 1, lv->mark[i].name, T_S, c);
        }
        plan_lane(v, g, &lv->plan);
        if (!stands) return;
        int hx = g->x + lv->head;                               /* through the rail as well: one line across both lanes */
        cv_rect(v, hx - 2, lt, 6, lb - lt, T_BG);
        cv_rect(v, hx, g->y, 2, g->h, T_HEAD);
        if (!g->thin) cv_tri(v, hx, g->meet > 0 ? lt + 7 : lb - 8, 7, 8, g->meet > 0 ? -1 : 1, T_HEAD);
    }
    if (lv->deck) {
        char t[2] = { (char)('0' + lv->deck), 0 };
        cv_rect(v, g->x, g->y, TAB_W, g->h - 2, lv->msg == 1 ? T_EDGE : deck_color(lv->deck - 1));
        cv_text_mid(v, g->x, g->y, TAB_W, g->h - 2, t, T_S, T_INK);
    }
    if (lv->msg) lane_says(v, g->x, g->w, mid, g->thin ? T_S : T_M, lv);
}
void lane_draw(struct cv *v, const struct lane_geom *g, const struct lane_view *lv, const uint16_t *ring)
{
    if (!lv->phase || lane_bare(lv->msg)) { lane_part(v, g, lv, ring); return; }
    struct lane_geom h = *g;
    h.only = LANE_GOES; lane_part(v, &h, lv, ring);
    cv_slide(v, g->x, lane_top(g), g->w, g->h - LANE_RAIL, lv->phase, 0);
    h.only = LANE_STANDS; lane_part(v, &h, lv, ring);
}
