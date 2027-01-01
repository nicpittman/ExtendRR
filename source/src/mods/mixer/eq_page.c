/* eq_page.c -- ExtendRR: MODS menu > Effects > EQ and knobs: the picture below its rows.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rows are ordinary ones (menu/settings.c). This draws what the EQ knobs do to the sound right now, 20 Hz to 20 kHz, one
 * line per deck in its colour, and says it in words: LOW -12, MID 0, HIGH OUT. It moves with the knobs. In grey: what the
 * player's own EQ does with the knobs in the same places. While another style is being chosen it shows that one, before it is taken.
 *
 *   EQ         worked out from the very numbers the sound uses (eqset_row).
 *   ISOLATOR   three bands that are split and added again. Measured in the player's own code (tones, 2026-12-24): splits of 24 dB per
 *              octave at 284 Hz and 4.65 kHz, full left silence, full right +6 dB (+12 with that style). The gains are read from its table.
 *
 * Worked out again only when a knob or the style changed; drawing is integers only. Menu thread.
 */
#include "../../core/xrr.h"
#include "../../ask/page.h"
#include "eq_draw.h"
#include "eqset.h"
#include "mixer.h"

#define MAX_W   400                              /* points of a curve, one a pixel */
#define SPLIT_LOW  284
#define SPLIT_HIGH 4650

static struct { int knob[2][3], known[2], iso, style[2]; } g;      /* HIGH, MID, LOW as the player's steps 0..255; iso: EQ CURVE is ISOLATOR */

/* ------------------------------- the curves ------------------------------ */
enum { CV_OWN, CV_NOW = CV_OWN + 2, CV_N = CV_NOW + 2 };      /* the player's own with these knobs, grey; what is heard. + deck */
static short g_y[CV_N][MAX_W + 1];               /* from the top of the graph, in 1/16 pixel */
static uint8_t g_on[CV_N];
static float g_v[MAX_W + 1];
static int g_w, g_h;

static float db_of(float gain) { const float r[5] = { gain, 0, 0, 0, 0 }, *row[1] = { r }; return gain > 1e-7f ? eqp_db(row, 1, 1) : -200; }
static float up4(float v, float at) { float a = v / (2 - v), b = at / (2 - at); return v >= 2 ? 1e9f : a * a / (b * b); }      /* (f / split)^4, as the bilinear filter has it */
static float iso_db(const float gain[3], float v, float lo, float hi)
{
    float a = up4(v, lo), b = up4(v, hi);
    return db_of(gain[EQ600_LOW] / (1 + a) + a / (1 + a) * (gain[EQ600_MID] + gain[EQ600_HI] * b) / (1 + b));
}
int eqd_centred(const int *k) { return k[0] >= 126 && k[0] <= 129 && k[1] >= 124 && k[1] <= 131 && k[2] >= 126 && k[2] <= 129; }      /* the player's flat steps */
int eqd_curve(int style, const int *custom, const int knob[3], int iso, const float *v, int w, int h, short *out)
{
    float r[3][5], gain[3], split[2]; const float *row[3] = { r[0], r[1], r[2] };
    for (int b = 0; b < 3; b++) {
        if (iso && (gain[b] = xrr_mixer_iso_gain(style == EQP_DJM600, knob[b])) < 0) return 0;
        if (!iso && eqset_row(style, custom, b, knob[b], r[b], NULL)) return 0;
    }
    eqp_points(2, SPLIT_LOW, SPLIT_HIGH, split);
    for (int i = 0; i <= w; i++) {
        float db = iso ? iso_db(gain, v[i], split[0], split[1]) : eqp_db(row, 3, v[i]);
        int y = (int)((DB_TOP - db) * (float)(h * SUB) / (DB_TOP - DB_LOW) + 0.5f);
        out[i] = (short)(y < 0 ? 0 : y > h * SUB ? h * SUB : y);
    }
    return 1;
}
static void curve(int cv, int style, int deck, int iso) { g_on[cv] |= eqd_curve(style, xrr_mixer_eq_custom(deck), g.knob[deck], iso, g_v, g_w, g_h, g_y[cv]); }
/* at 0 Hz, at the band's centre, at half the sampling rate */
int eqd_level(int style, const int *custom, const int knob[3], int band, int iso)
{
    float r[5], v = band == EQ600_LOW ? 0 : 2, db = -200, gain; const float *row[1] = { r };
    if (iso) { gain = xrr_mixer_iso_gain(style == EQP_DJM600, knob[band]); db = gain < 0 ? 0 : db_of(gain); }
    else {
        if (eqset_row(style, custom, band, knob[band], r, NULL)) return 0;
        if (band == EQ600_MID) { float f = eqset_centre(style, custom); eqp_points(1, f, f, &v); }
        db = eqp_db(row, 1, v);
    }
    return (int)(db < 0 ? db - 0.5f : db + 0.5f);
}

/* ------------------------------- the pixels ------------------------------ */
static void tint(const page_pen *p, int gx, int gy, const short *y, uint16_t c) { eqd_tint(p, gx, gy, g_w, g_h, y, 3, c); }
static void line(const page_pen *p, int gx, int gy, const short *y, int thick, uint16_t c) { eqd_line(p, gx, gy, g_w, g_h, y, thick, c); }
static int at_hz(int hz) { float v; int lo = 0, hi = g_w; eqp_points(1, (float)hz, (float)hz, &v); while (lo < hi) { int m = (lo + hi) / 2; if (g_v[m] < v) lo = m + 1; else hi = m; } return lo; }
static int bright(int d) { return d ? PC_DECK2 : PC_DECK1; }

static void graph(const page_pen *p, int x, int y, int w, int h, const int style[2], int iso)
{
    static const signed char D[] = { 12, 0, -12, -24 };
    static const struct { short hz; const char *t; } F[] = { { 100, "100 Hz" }, { 1000, "1 kHz" }, { 10000, "10 kHz" } };
    int cap = p->cap(PEN_SMALL), left = p->text_w(PEN_SMALL, "+12") + 6, gx = x + left, gw = w - left, grey = 0;
    if (gw > MAX_W) gw = MAX_W;
    if (gw != g_w) eqp_points(gw + 1, 20, 20000, g_v);
    int hz = h > 90;                             /* small: the lines without their numbers, there is more to see */
    g_w = gw; g_h = h - (hz ? cap + 6 : 0);
    memset(g_on, 0, sizeof g_on);
    for (int d = 0; d < 2; d++) if (g.known[d]) {
        curve(CV_NOW + d, style[d], d, iso);
        if (style[d] != EQP_STOCK && !eqd_centred(g.knob[d])) curve(CV_OWN + d, EQP_STOCK, d, iso);
        grey |= g_on[CV_OWN + d];
    }
    for (unsigned i = 0; i < sizeof D; i++) {
        int yy = y + (DB_TOP - D[i]) * g_h / (DB_TOP - DB_LOW), ty = yy - cap / 2; char t[8];
        snprintf(t, sizeof t, D[i] > 0 ? "+%d" : "%d", D[i]);
        p->fill(gx, yy, g_w, 1, D[i] ? p->c[PC_LINE] : p->c[PC_DIM]);
        p->text(gx - 6 - p->text_w(PEN_SMALL, t), ty < y ? y : ty, PEN_SMALL, t, p->c[PC_DIM], p->c[PC_BG]);
    }
    for (unsigned i = 0; i < sizeof F / sizeof *F; i++) {
        int xx = gx + at_hz(F[i].hz);
        p->fill(xx, y, 1, g_h, p->c[PC_LINE]);
        if (hz) p->text(xx - p->text_w(PEN_SMALL, F[i].t) / 2, y + g_h + 5, PEN_SMALL, F[i].t, p->c[PC_DIM], p->c[PC_BG]);
    }
    if (grey) p->text(gx + g_w - p->text_w(PEN_SMALL, "Grey: STOCK") - 2, y + g_h - cap - 6, PEN_SMALL, "Grey: STOCK", p->c[PC_DIM], p->c[PC_BG]);
    for (int d = 1; d >= 0; d--) if (g_on[CV_NOW + d]) tint(p, gx, y, g_y[CV_NOW + d], p->c[bright(d)]);
    for (int d = 0; d < 2; d++) if (g_on[CV_OWN + d]) line(p, gx, y, g_y[CV_OWN + d], SUB * 3 / 2, p->c[PC_DIM]);
    for (int d = 1; d >= 0; d--) if (g_on[CV_NOW + d]) line(p, gx, y, g_y[CV_NOW + d], SUB * 5 / 2, p->c[bright(d)]);
}
/* "DECK 1  LOW OUT  MID 0  HIGH +6": in the order of the knobs from below. -> how wide; paint 0: only measured */
static int in_words(const page_pen *p, int x, int y, int d, int style, int iso, int paint)
{
    static const struct { int band; const char *t; } B[] = { { EQ600_LOW, "LOW " }, { EQ600_MID, "MID " }, { EQ600_HI, "HIGH " } };
    char t[12]; int at = x + p->text_w(PEN_SMALL, d ? "DECK 2" : "DECK 1");
    if (paint) p->text(x, y, PEN_SMALL, d ? "DECK 2" : "DECK 1", p->c[bright(d)], p->c[PC_BG]);
    for (int i = 0; i < 3; i++) {
        int db = eqd_level(style, xrr_mixer_eq_custom(d), g.knob[d], B[i].band, iso);
        if (db <= OUT_DB) snprintf(t, sizeof t, "OUT"); else snprintf(t, sizeof t, db > 0 ? "+%d" : "%d", db);
        at += 12;
        if (paint) p->text(at, y, PEN_SMALL, B[i].t, p->c[PC_DIM], p->c[PC_BG]);
        at += p->text_w(PEN_SMALL, B[i].t);
        if (paint) p->text(at, y, PEN_SMALL, t, p->c[db ? PC_TEXT : PC_DIM], p->c[PC_BG]);
        at += p->text_w(PEN_SMALL, "-26");       /* the same place whatever stands there */
    }
    return at - x;
}
static void draw(const page_pen *p, int offer)
{
    int prof[EQP_N], n = xrr_mixer_eq_styles(prof), style[2], iso = g.iso, line_h = p->cap(PEN_SMALL) + 8;
    for (int d = 0; d < 2; d++) style[d] = offer >= 0 && offer < n ? prof[offer] : g.style[d];
    if (!g.known[0] && !g.known[1]) return;      /* not the player we know, or Mixer is off: no picture */
    int one = in_words(p, 0, 0, 0, style[0], iso, 0) <= p->w / 2 - 6, lines = one ? 1 : 2, y = p->y + p->h - lines * line_h + 6;
    graph(p, p->x, p->y + 4, p->w, y - 8 - p->y - 4, style, iso);
    for (int d = 0; d < 2; d++) if (g.known[d]) in_words(p, one ? p->x + d * (p->w / 2 + 6) : p->x, one ? y : y + d * line_h, d, style[d], iso, 1);
}
static int tick(long now)
{
    int k[3], iso = 0, i = 0, moved = 0;
    (void)now;
    for (int d = 0; d < 2; d++) {
        int known = eqset_knobs(d, k, &i) == 0, style = xrr_mixer_eq(d);
        if (known != g.known[d] || style != g.style[d]) moved = 1;
        g.known[d] = known; g.style[d] = style;
        if (!known) continue;
        iso |= i;
        for (int b = 0; b < 3; b++) {            /* one step to and fro is a worn knob, not a hand */
            int m = k[b] - g.knob[d][b];
            if (m > 1 || m < -1 || (m && (k[b] == 0 || k[b] == 255 || (eqd_centred(k) && !eqd_centred(g.knob[d]))))) { memcpy(g.knob[d], k, sizeof k); moved = 1; }
        }
    }
    if (iso != g.iso) { g.iso = iso; moved = 1; }
    return moved;
}
const menu_under xrr_eq_under = { tick, draw };
