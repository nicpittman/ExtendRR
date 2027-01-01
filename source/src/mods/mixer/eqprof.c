/* eqprof.c -- ExtendRR: the channel EQ's profiles as coefficient tables. See eqprof.h.
 *
 * Copyright (C) 2026 Johan Li and contributors, and Nic Pittman (ExtendRR).
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "eqprof.h"

/* Band order: HIGH, MID, LOW. The player's own numbers are measured from its tables; the others were chosen so that three
 * knobs left leave no gap (least cut of all three together: player 11.8 dB, WIDE 18.5, PRECISE 5.9, SUB 7.6). */
const eqp_shape EQP_PLAYER  = {{ { 2182.25f, 0.5f  }, { 1000, 0.11026f }, { 250, 0.66667f } }};
const eqp_shape EQP_WIDE    = {{ { 1600, 0.42f }, { 1000, 0.11f }, { 400, 0.5f } }};
const eqp_shape EQP_PRECISE = {{ { 3200, 0.7f  }, { 1000, 0.2f  }, { 200, 0.7f } }};
const eqp_shape EQP_SUB     = {{ { 2182.25f, 0.5f }, { 500, 0.15f }, { 100, 0.7f } }};

/* -------------------------------- CUSTOM --------------------------------- */
static const short LOWS[]  = { 60, 70, 80, 90, 100, 120, 140, 160, 180, 200, 225, 250, 280, 320, 360, 400 };
static const short MIDS[]  = { 400, 450, 500, 560, 630, 700, 800, 900, 1000, 1100, 1250, 1400, 1600, 1800, 2000, 2250, 2500 };
static const short HIGHS[] = { 1500, 1600, 1800, 2000, 2200, 2500, 2800, 3200, 3600, 4000, 4500, 5000, 5500, 6000 };
static const short FROMS[] = { 0, 1, 2, 3 };
static const eqp_shape *const FROM[] = { &EQP_PLAYER, &EQP_WIDE, &EQP_PRECISE, &EQP_SUB };
static const struct { const short *v; int n; } LIST[EQC_N] = {
    { LOWS, sizeof LOWS / 2 }, { MIDS, sizeof MIDS / 2 }, { HIGHS, sizeof HIGHS / 2 }, { FROMS, sizeof FROMS / 2 } };
const uint8_t EQC_BAND[] = { EQ600_LOW, EQ600_MID, EQ600_HI };
int eqc_count(int what) { return LIST[what].n; }
int eqc_value(int what, int k) { return LIST[what].v[k < 0 ? 0 : k >= LIST[what].n ? LIST[what].n - 1 : k]; }
int eqc_nearest(int what, int v)
{
    int best = 0, d = 1 << 30;
    for (int k = 0; k < LIST[what].n; k++) { int e = LIST[what].v[k] - v; if (e < 0) e = -e; if (e < d) { d = e; best = k; } }
    return best;
}
void eqc_start(int from, int k[EQC_N])
{
    k[EQC_FROM] = from;
    for (int w = EQC_LOW; w <= EQC_HIGH; w++) k[w] = eqc_nearest(w, (int)(FROM[from & 3]->band[EQC_BAND[w]].f + 0.5f));
}
void eqc_shape(const int k[EQC_N], eqp_shape *s)
{
    int own[EQC_N];
    eqc_start(k[EQC_FROM] & 3, own);
    *s = *FROM[k[EQC_FROM] & 3];                 /* the widths and slopes are that profile's, and a band that was not moved is too */
    for (int w = EQC_LOW; w <= EQC_HIGH; w++) if (k[w] != own[w]) s->band[EQC_BAND[w]].f = (float)eqc_value(w, k[w]);
}

/* ------------------------------ small math ------------------------------- */
static const double PI = 3.14159265358979323846, LN10_20 = 0.11512925464970228420;
static double sine(double x)                     /* |x| <= pi */
{
    double x2 = x * x, t = x, s = x;
    for (int k = 1; k < 12; k++) { t *= -x2 / ((2 * k) * (2 * k + 1)); s += t; }
    return s;
}
static double gain_of(double db)                 /* 10 ^ (db / 20), db -40 .. 40 */
{
    double x = db * LN10_20 / 16, t = 1, s = 1;
    for (int i = 1; i < 14; i++) { t *= x / i; s += t; }
    for (int i = 0; i < 4; i++) s *= s;
    return s;
}
static double root(double x) { double y = x > 1 ? x : 1; for (int i = 0; i < 40; i++) y = 0.5 * (y + x / y); return y; }
void eqc_middle(int k[EQC_N]) { k[EQC_MID] = eqc_nearest(EQC_MID, (int)(1.25 * root((double)eqc_value(EQC_LOW, k[EQC_LOW]) * eqc_value(EQC_HIGH, k[EQC_HIGH])) + 0.5)); }      /* 250 and 2200, 400 and 1600, 200 and 3200: 1000 */
static float log2_f(float a)                     /* within 0.00002 */
{
    union { float f; uint32_t u; } v = { a };
    int e = (int)((v.u >> 23) & 0xff) - 127;
    v.u = (v.u & 0x007fffffu) | 0x3f800000u;
    if (v.f > 1.41421356f) { v.f *= 0.5f; e++; }
    float z = (v.f - 1) / (v.f + 1), z2 = z * z;
    return (float)e + z * (2.88539082f + z2 * (0.96179694f + z2 * (0.57707816f + z2 * 0.41219869f)));
}

/* --------------------------------- rows ---------------------------------- */
void eqp_row(int band, float f, float q, double db, float out[5])
{
    double w = PI * f / EQ600_FS, K = sine(w) / sine(w + PI / 2), k2 = K * K, a = gain_of(db < 0 ? db : -db), s = root(a), n[3];
    double d[3] = { 1 + K / q + k2, 2 * (k2 - 1), 1 - K / q + k2 };          /* the part that stays */
    if (band == EQ600_LOW)      { n[0] = 1 + K * s / q + k2 * a; n[1] = 2 * (k2 * a - 1); n[2] = 1 - K * s / q + k2 * a; }
    else if (band == EQ600_HI)  { n[0] = a + K * s / q + k2;     n[1] = 2 * (k2 - a);     n[2] = a - K * s / q + k2; }
    else                        { n[0] = 1 + K * a / q + k2;     n[1] = d[1];             n[2] = 1 - K * a / q + k2; }
    if (db == 0) memcpy(n, d, sizeof n);
    const double *b = db <= 0 ? n : d, *c = db <= 0 ? d : n;
    /* The gain at 0 Hz is (b0 + b1 + b2) / (1 + a1 + a2), and with a corner at 60 Hz these sums are a few millionths: rounded
     * on its own, each number would make neighbouring steps uneven (0.4 dB). So the last one makes up for the others */
    out[0] = (float)(b[0] / c[0]); out[1] = (float)(b[1] / c[0]); out[2] = (float)((b[0] + b[1] + b[2]) / c[0] - out[0] - out[1]);
    out[3] = (float)(c[1] / c[0]); out[4] = (float)((c[0] + c[1] + c[2]) / c[0] - 1.0 - out[3]);
}

double eqp_player_db(int band, const float *t, int r)
{
    static const float MID_F = 1000;
    double db = eq600_gain_db(t + 5 * r, band == EQ600_LOW ? 0.0 : band == EQ600_HI ? EQ600_FS / 2 : MID_F);
    return db < 0.004 && db > -0.004 ? 0 : db;                               /* the flat steps around the middle */
}

/* -------------------------------- curves --------------------------------- */
void eqp_points(int n, float from, float to, float *v)
{
    double oct = log2_f(to / from), per = n > 1 ? oct / (n - 1) : 0;
    for (int i = 0; i < n; i++) {
        double f = from * gain_of(per * i * 6.0205999132796239), w = 2 * PI * f / EQ600_FS;
        double s = sine(w / 2);
        v[i] = (float)(2 * s * s);               /* 1 - cos w, not cos w: at 20 Hz a float has no digits left for that */
    }
}
/* |b0 + b1 z + b2 z^2|^2 = (b0 + b1 + b2)^2 - 2 (b0 b1 + b1 b2) (1 - cos w) - 2 b0 b2 (1 - cos 2w) */
static double square(double b0, double b1, double b2, double v)
{
    double s = b0 + b1 + b2;
    return s * s - 2 * b1 * (b0 + b2) * v - 4 * b0 * b2 * v * (2 - v);       /* 1 - cos 2w = 2 v (2 - v) */
}
float eqp_db(const float *const *row, int rows, float v)
{
    double n = 1, d = 1;
    for (int i = 0; i < rows; i++) { const float *r = row[i]; n *= square(r[0], r[1], r[2], v); d *= square(1, r[3], r[4], v); }
    if (!(n > 1e-30) || !(d > 1e-30)) return -200;
    return 3.01029996f * (log2_f((float)n) - log2_f((float)d));
}

/* --------------------------------- build --------------------------------- */
#define N_CHECK 48
#define WHY(...) do { if (why && n) snprintf(why, n, __VA_ARGS__); return -1; } while (0)
static float sum_most(const float *const row[3], const float *v)      /* the three together: the loudest point */
{
    float m = -999;
    for (int i = 0; i < N_CHECK; i++) { float g = eqp_db(row, 3, v[i]); if (g > m) m = g; }
    return m;
}
static float player_most(const float *const stock[3], const float *v)
{
    const float *row[3] = { stock[0] + 5 * 255, stock[1] + 5 * 255, stock[2] + 5 * 255 };
    return sum_most(row, v);
}
double eqp_cap(const eqp_shape *s, const float *const stock[3])
{
    float v[N_CHECK], full[3][5];
    const float *const row[3] = { full[0], full[1], full[2] };
    eqp_points(N_CHECK, 20, 20000, v);
    float most = player_most(stock, v) + 0.01f;
    for (int i = 0; i < 40; i++) {               /* down to +3.6 dB */
        double cap = 1 - 0.01 * i;
        for (int b = 0; b < 3; b++) eqp_step(s, cap, b, stock[b], 255, full[b]);
        if (sum_most(row, v) <= most) return cap;
    }
    return 0;
}
void eqp_step(const eqp_shape *s, double cap, int band, const float *stock, int r, float out[5])
{
    double db = eqp_player_db(band, stock, r);
    eqp_row(band, s->band[band].f, s->band[band].q, db > 0 ? db * cap : db, out);
}
int eqp_build(const eqp_shape *s, const float *const stock[3], float *out, double *top, char *why, size_t n)
{
    static const float QMIN = 0.05f, QMAX = 0.7072f;          /* above 0.707 a shelf overshoots its own gain */
    float v[N_CHECK];
    eqp_points(N_CHECK, 20, 20000, v);
    float most = player_most(stock, v);
    if (!(most > 6 && most < 10)) WHY("the player's three bands at full right give %+.2f dB, not about +8.6", (double)most);
    for (int b = 0; b < 3; b++) {
        if (!(s->band[b].f >= 20 && s->band[b].f <= 16000 && s->band[b].q >= QMIN && s->band[b].q <= QMAX)) WHY("band %d: %.0f Hz, Q %.2f", b, (double)s->band[b].f, (double)s->band[b].q);
        double l = eqp_player_db(b, stock[b], 0), r = eqp_player_db(b, stock[b], 255);
        if (!(l > -30 && l < -20 && r > 5.9 && r < 6.1)) WHY("the player's band %d runs from %.1f to %+.1f dB", b, l, r);
        if (eqp_player_db(b, stock[b], 128) != 0) WHY("the player's band %d is not flat in the middle", b);
    }
    double cap = eqp_cap(s, stock);
    if (!(cap > 0)) WHY("the three bands add up too much");
    for (int b = 0; b < 3; b++) {
        double last = -100;
        for (int r = 0; r < EQ600_ROWS; r++) {
            float *o = out + b * EQP_FLOATS + 5 * r;
            double db = eqp_player_db(b, stock[b], r);
            if (db < last - 0.01) WHY("the player's band %d: step %d is below step %d", b, r, r - 1);
            last = db;
            eqp_step(s, cap, b, stock[b], r, o);
            for (int k = 0; k < 5; k++) if (!(o[k] > -4 && o[k] < 4)) WHY("band %d step %d", b, r);
            if (!(eq600_pole(o) < 0.9999)) WHY("band %d step %d: pole %.5f", b, r, eq600_pole(o));
        }
    }
    if (top) *top = cap * 6;
    return 0;
}
