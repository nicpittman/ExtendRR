/* eq_style.c -- ExtendRR: MODS menu > EQ and knobs > EQ style: the page with the large curve.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h, made to be used while playing. The curve is what the EQ knobs of the mixer do to the sound, and moves with
 * them. Behind it: what each knob takes out when it is turned right down, and the two borders between LOW, MID and HI with their Hz.
 *   TURN       goes through the styles; the curve shows each of them, nothing is heard of it yet
 *   PUSH       takes it. On the one that is on: the player's own EQ, and again: back to it
 *   DECK 1/2   both decks, deck 1, deck 2
 *   BACK       leaves; everything stays as it is
 * OWN has borders to move: once it is taken, TURN moves the one of the knob that was touched last, LOW or HI, and it is heard at rest.
 * PUSH is the player's own EQ there too, BACK is back to the styles. The middle of MID goes with the borders.
 *
 * Everything is heard through eqset.c, which walks from one style to the next in small steps. Menu thread.
 */
#include "../../core/xrr.h"
#include "../../ask/page.h"
#include "../../ask/settings.h"
#include "eq_draw.h"
#include "eqset.h"
#include "mixer.h"

#define EB_W     780                             /* points of a curve, one a pixel */
#define EB_REST  150                             /* ms without a turn until a moved border is heard */
#define EB_TOUCH 3                               /* so many of the player's 256 steps are a hand, less may be a worn knob */

static const char *const EB_NAME[EQP_N] = { "STOCK", "+12 DB", "WIDE", "PRECISE", "SUB", "OWN" };      /* as EQP_ counts them */
static const char *const EB_SAY[EQP_N] = {
    [EQP_STOCK] = "The stock EQ of the player.",
    [EQP_SUB_] = "LOW changes only the deepest bass. The bass line stays.",
    [EQP_WIDE_] = "Each knob works on a wider band. LOW reaches into the mids.",
    [EQP_PRECISE_] = "Each knob changes only its own band.",
    [EQP_DJM600] = "Like STOCK, but fully right is louder: +12 dB, not +6.",
    [EQP_CUSTOM] = "You set the borders between LOW, MID and HI.",
};
const char *xrr_eq_word(int style) { return style >= 0 && style < EQP_N ? EB_NAME[style] : "?"; }

static struct {
    int who, cur, own, edge;                     /* for which decks; the style under the knob; own: TURN moves a border, EQC_LOW or EQC_HIGH */
    int k[EQC_N];                                /* OWN's places as shown */
    int wait; long since;                        /* a moved border is not heard yet; since: -1 = the next tick starts the clock */
    int refused;                                 /* the last push was; 2 = Club lock */
    int knob[2][3], ref[2][3], known[2], iso;    /* as eqset_knobs has them */
    int style[2];
} E;
static int e_mine[2], e_deck, e_edge = EQC_LOW;  /* the style each deck had before STOCK; the deck shown and the border moved last. They outlive the page */

static int e_on(int style) { return (!(E.who & 1) || xrr_mixer_eq(0) == style) && (!(E.who & 2) || xrr_mixer_eq(1) == style); }
static int e_first(void) { return E.who == 2; }  /* the deck whose values are shown, with both: deck 1 */
static int e_same(void) { return xrr_mixer_eq(0) == xrr_mixer_eq(1) && (xrr_mixer_eq(0) != EQP_CUSTOM || !memcmp(xrr_mixer_eq_custom(0), xrr_mixer_eq_custom(1), sizeof E.k)); }

/* ------------------------------- the curves ------------------------------ */
static short e_y[6][EB_W + 1];                   /* 0..2: a knob right down, HIGH MID LOW; 3: in grey; 4, 5: deck 1, 2 */
static float e_v[EB_W + 1];
static int e_w;
static const eqp_shape *e_shape(int style, const int *k)
{
    static eqp_shape own;
    if (style == EQP_CUSTOM) { eqc_shape(k, &own); return &own; }
    return style == EQP_WIDE_ ? &EQP_WIDE : style == EQP_PRECISE_ ? &EQP_PRECISE : style == EQP_SUB_ ? &EQP_SUB : &EQP_PLAYER;
}
static int e_x(float hz) { float v; int lo = 0, hi = e_w; eqp_points(1, hz, hz, &v); while (lo < hi) { int m = (lo + hi) / 2; if (e_v[m] < v) lo = m + 1; else hi = m; } return lo; }
static int e_round(float hz) { int f = (int)(hz + 0.5f); return f > 1000 ? (f + 50) / 100 * 100 : f; }      /* the player's own is 2182 Hz: 2200, as in ExtendRR.txt */

static void e_arrow(const page_pen *p, int x, int y, int d, uint16_t c) { for (int i = 0; i < 6; i++) p->fill(x + d * i, y - 5 + i, 1, 11 - 2 * i, c); }
/* a border: its line, and its Hz on a plate. live: TURN moves it */
static void e_border(const page_pen *p, int gx, int gy, int gh, float hz, int live, int own)
{
    char t[16]; int x = gx + e_x(hz), h = p->cap(PEN_SMALL) + 10, w, a;
    uint16_t bg = p->c[live ? PC_TEXT : own ? PC_DIM : PC_LINE];
    snprintf(t, sizeof t, "%d Hz", e_round(hz));
    w = p->text_w(PEN_SMALL, t) + 12; a = x - w / 2;
    if (a < gx + 10) a = gx + 10;
    if (a + w > gx + e_w - 10) a = gx + e_w - 10 - w;
    p->fill(x - live, gy, 1 + 2 * live, gh, p->c[own ? PC_TEXT : PC_DIM]);
    p->fill(a, gy, w, h, bg);
    p->text(a + 6, gy + 5, PEN_SMALL, t, p->c[live || own ? PC_BG : PC_TEXT], bg);
    if (live) { e_arrow(p, a - 3, gy + h / 2, -1, p->c[PC_TEXT]); e_arrow(p, a + w + 2, gy + h / 2, 1, p->c[PC_TEXT]); }
}
/* LOW, MID, HI above their part of the curve, each with what its knob does now; two decks that differ: both */
static void e_bands(const page_pen *p, int gx, int y, const int at[4])
{
    static const struct { int band; const char *t; } B[] = { { EQ600_LOW, "LOW" }, { EQ600_MID, "MID" }, { EQ600_HI, "HI" } };
    int from = gx;
    for (int i = 0; i < 3; i++) {
        char v[2][8]; int n = 0, w = p->text_w(PEN_TEXT, B[i].t), d0 = 0;
        for (int d = 0; d < 2; d++) if (E.who >> d & 1 && E.known[d]) {
            int db = eqd_level(E.cur, E.k, E.knob[d], B[i].band, E.iso);
            if (db <= OUT_DB) snprintf(v[n], sizeof v[n], "OUT"); else snprintf(v[n], sizeof v[n], db > 0 ? "+%d" : "%d", db);
            if (n && !strcmp(v[0], v[1])) continue;
            if (!n) d0 = d;
            n++;
        }
        for (int k = 0; k < n; k++) w += 8 + p->text_w(PEN_TEXT, v[k]);
        int x = gx + (at[i] + at[i + 1]) / 2 - w / 2, end = gx + e_w - w;
        if (x < from) x = from;
        if (x > end) x = end;
        x = p->text(x, y, PEN_TEXT, B[i].t, p->c[PC_DIM], p->c[PC_BG]);
        for (int k = 0; k < n; k++) x = p->text(x + 8, y, PEN_TEXT, v[k], p->c[!strcmp(v[k], "0") ? PC_DIM : n < 2 ? PC_TEXT : d0 + k ? PC_DECK2 : PC_DECK1], p->c[PC_BG]);
        from = x + 12;
    }
}
static int e_flat(void) { return !((E.who & 1) && E.known[0] && !eqd_centred(E.knob[0])) && !((E.who & 2) && E.known[1] && !eqd_centred(E.knob[1])); }
static void e_graph(const page_pen *p, int x, int y, int w, int h)
{
    static const signed char D[] = { 12, 0, -12, -24 };
    static const struct { short hz; const char *t; } F[] = { { 100, "100" }, { 1000, "1 k" }, { 10000, "10 kHz" }, { 50, "50" }, { 200, "200" }, { 500, "500" }, { 2000, "2 k" }, { 5000, "5 k" } };      /* the first three where there is little room */
    int cap = p->cap(PEN_SMALL), left = p->text_w(PEN_SMALL, "+12") + 8, gx = x + left, gw = w - left, top = p->cap(PEN_TEXT) + 9, gy = y + top, gh = h - top - cap - 7, was = e_first();
    const eqp_shape *s = e_shape(E.cur, E.k);
    float lo = s->band[EQ600_LOW].f, hi = s->band[EQ600_HI].f; int at[4], own = E.cur == EQP_CUSTOM;
    if (gw > EB_W) gw = EB_W;
    if (gw != e_w) eqp_points(gw + 1, 20, 20000, e_v);
    e_w = gw; at[0] = 0; at[1] = e_x(lo); at[2] = e_x(hi); at[3] = gw;
    e_bands(p, gx, y, at);
    for (unsigned i = 0; i < sizeof D; i++) {
        int yy = gy + (DB_TOP - D[i]) * gh / (DB_TOP - DB_LOW); char t[8];
        snprintf(t, sizeof t, D[i] > 0 ? "+%d" : "%d", D[i]);
        p->fill(gx, yy, gw, 1, p->c[PC_LINE]);
        p->text(gx - 8 - p->text_w(PEN_SMALL, t), i ? yy - cap / 2 : yy, PEN_SMALL, t, p->c[PC_DIM], p->c[PC_BG]);
    }
    for (int i = 0; i < (w > 500 ? 8 : 3); i++) {
        int tw = p->text_w(PEN_SMALL, F[i].t), a = gx + e_x(F[i].hz) - tw / 2;
        p->text(a + tw > x + w ? x + w - tw : a, gy + gh + 6, PEN_SMALL, F[i].t, p->c[PC_DIM], p->c[PC_BG]);
    }
    for (int b = 0; b < 3; b++) {                /* each knob right down, alone */
        int kn[3] = { 128, 128, 128 }; kn[b] = 0;
        if (eqd_curve(E.cur, E.k, kn, E.iso, e_v, gw, gh, e_y[b])) eqd_tint(p, gx, gy, gw, gh, e_y[b], 4, p->c[PC_DIM]);
    }
    e_border(p, gx, gy, gh, lo, E.own && E.edge == EQC_LOW, own);
    e_border(p, gx, gy, gh, hi, E.own && E.edge == EQC_HIGH, own);
    if (E.known[was] && !e_flat()) {             /* in grey: what is heard while another one is looked at; else the player's own */
        int on = xrr_mixer_eq(was), st = on != E.cur ? on : EQP_STOCK; char t[24];
        if (st != E.cur && eqd_curve(st, xrr_mixer_eq_custom(was), E.knob[was], E.iso, e_v, gw, gh, e_y[3])) {
            snprintf(t, sizeof t, "Grey: %s", EB_NAME[st]);
            eqd_line(p, gx, gy, gw, gh, e_y[3], SUB * 2, p->c[PC_DIM]);
            p->text(gx + gw - p->text_w(PEN_SMALL, t) - 4, gy + gh - cap - 6, PEN_SMALL, t, p->c[PC_DIM], p->c[PC_BG]);
        }
    }
    for (int d = 1; d >= 0; d--) if (E.who >> d & 1 && E.known[d] && eqd_curve(E.cur, E.k, E.knob[d], E.iso, e_v, gw, gh, e_y[4 + d]))
        eqd_line(p, gx, gy, gw, gh, e_y[4 + d], SUB * 3, p->c[d ? PC_DECK2 : PC_DECK1]);
}

/* ---------------------------------- draw --------------------------------- */
static int e_plate(const page_pen *p, int x, int y, int w, const char *t, uint16_t fg, uint16_t bg)
{
    p->fill(x, y, w, p->chip_h, bg);
    p->text(x + (w - p->text_w(PEN_SMALL, t)) / 2, y + (p->chip_h - p->cap(PEN_SMALL)) / 2, PEN_SMALL, t, fg, bg);
    return x + w;
}
static void e_frame(const page_pen *p, int x, int y, int w, int h, uint16_t c) { p->fill(x, y, w, 2, c); p->fill(x, y + h - 2, w, 2, c); p->fill(x, y, 2, h, c); p->fill(x + w - 2, y, 2, h, c); }
/* words over at most `lines` lines; -> how many */
static int e_words(const page_pen *p, int y, int lines, const char *t, uint16_t c)
{
    char l[96]; int had = 0;
    while (*t && had < lines) {
        size_t cut = strlen(t);
        if (cut >= sizeof l) cut = sizeof l - 1;
        for (;; cut--) {
            memcpy(l, t, cut); l[cut] = 0;
            if (!cut || ((!t[cut] || t[cut] == ' ') && p->text_w(PEN_SMALL, l) <= p->w)) break;
        }
        if (!cut) return had;
        p->text(p->x, y + had++ * (p->cap(PEN_SMALL) + 8), PEN_SMALL, l, c, p->c[PC_BG]);
        for (t += cut; *t == ' '; t++) { }
    }
    return had;
}
static void draw(const page_pen *p)
{
    static const char *const FOR[3] = { "BOTH DECKS", "DECK 1", "DECK 2" };
    int prof[EQP_N], n = xrr_mixer_eq_styles(prof), small = p->cap(PEN_SMALL), gap = 6, x = p->x, y = p->y, big = p->w > 500, tw = (p->w - (n - 1) * gap) / n, line = small + 8, names = 0;
    int ty = p->y + p->h - 2 * line - p->chip_h - 6, top = y + p->chip_h + 10; const char *t;
    for (int i = 0; i < (eqset_two() ? 3 : 1); i++) {
        int now = E.who == (i ? i : EQ_BOTH);
        x = e_plate(p, x, y, p->text_w(PEN_SMALL, FOR[i]) + 20, FOR[i], p->c[now ? PC_BG : PC_DIM], p->c[now ? PC_TEXT : PC_LINE]) + gap;
    }
    if (eqset_two()) { t = big ? "Choose with DECK 1/2" : "DECK 1/2"; p->text(p->x + p->w - p->text_w(PEN_SMALL, t), y + (p->chip_h - small) / 2, PEN_SMALL, t, p->c[PC_DIM], p->c[PC_BG]); }
    if (!E.known[0] && !E.known[1]) { e_words(p, top + 10, 3, "Not available: the stock EQ could not be read, or Mixer extras is off.", p->c[PC_TEXT]); return; }
    e_graph(p, p->x, top, p->w, ty - 8 - top);
    for (int i = 0; i < n; i++) names += p->text_w(PEN_SMALL, EB_NAME[prof[i]]) + gap;
    x = p->x;
    for (int i = 0; i < n; i++) {
        int st = prof[i], on = e_on(st), tx = x, w = big ? tw : p->text_w(PEN_SMALL, EB_NAME[st]) + (p->w + gap - names) / n, one = on ? 0 : E.who & 1 && xrr_mixer_eq(0) == st ? 1 : E.who & 2 && xrr_mixer_eq(1) == st ? 2 : 0; char nm[16];
        snprintf(nm, sizeof nm, one && big ? "%s (%d)" : "%s", EB_NAME[st], one);
        x = gap + e_plate(p, tx, ty, w, nm, p->c[on ? PC_BG : st == E.cur || one ? PC_TEXT : PC_DIM], p->c[on ? PC_ON : PC_LINE]);
        if (st == E.cur && !E.own) e_frame(p, tx, ty, w, p->chip_h, p->c[PC_TEXT]);
    }
    /* one sentence, and what one would ask next */
    y = ty + p->chip_h + 10;
    t = E.refused == 2 ? "Settings are locked. To unlock: MENU > Safety." : E.refused ? "The player refused the change. The EQ is unchanged." : E.own ? big ? "TURN moves the bright border. Touch LOW or HI on the mixer to choose the border." : "TURN moves the border. LOW or HI: choose it." : EB_SAY[E.cur];
    int had = e_words(p, y, 2, t, p->c[E.refused ? PC_WARN : PC_TEXT]);
    t = E.iso && E.cur != EQP_STOCK && E.cur != EQP_DJM600 ? big ? "No effect now: EQ curve is on ISOLATOR. This style is for EQUALIZER." : "No effect: EQ curve is on ISOLATOR."
      : E.own ? "Until power off. Profiles can save it." : e_flat() ? big ? "With the EQ knobs in the centre all styles sound the same." : "Turn an EQ knob: the curve moves." : NULL;
    if (t && had < 2) e_words(p, y + had * line, 1, t, p->c[PC_DIM]);
}

/* ---------------------------------- keys --------------------------------- */
static void own_places(void)                     /* what OWN is begun with: what it was, or, never touched, the style that is on */
{
    int none[EQC_N], on = xrr_mixer_eq(e_first());
    memcpy(E.k, xrr_mixer_eq_custom(e_first()), sizeof E.k);
    eqc_start(0, none);
    if (!memcmp(E.k, none, sizeof none) && on != EQP_CUSTOM) eqc_start(eqset_from(on), E.k);
}
static int take(int style)                       /* 0 = done */
{
    E.wait = 0;
    if (set_club()) { E.refused = 2; return -1; }
    for (int d = 0; d < 2; d++) if (E.who >> d & 1 && xrr_mixer_eq(d) != EQP_STOCK) e_mine[d] = xrr_mixer_eq(d);
    int rc = xrr_mixer_set_eq_deck(E.who, style, style == EQP_CUSTOM ? E.k : NULL);
    xrr_log("MENU_SET EQ style -> %s rc=%d%s", EB_NAME[style], rc, E.who == EQ_BOTH ? "" : E.who == 1 ? " (deck 1)" : " (deck 2)");
    E.refused = rc != 0;
    return rc;
}
static int look(void)                            /* the knobs now: 1 = something moved */
{
    int k[3], iso = 0, moved = 0, most = EB_TOUCH - 1, band = -1;
    for (int d = 0; d < 2; d++) {
        int i = 0, known = eqset_knobs(d, k, &i) == 0, style = xrr_mixer_eq(d), hand = 0;
        if (known != E.known[d] || style != E.style[d]) moved = 1;
        if (known && !E.known[d]) { memcpy(E.knob[d], k, sizeof k); memcpy(E.ref[d], k, sizeof k); }
        E.known[d] = known; E.style[d] = style;
        if (!known) continue;
        iso |= i;
        for (int b = 0; b < 3; b++) {            /* one step to and fro is a worn knob, not a hand */
            int m = k[b] - E.knob[d][b], t = k[b] - E.ref[d][b];
            if (m > 1 || m < -1 || (m && (k[b] == 0 || k[b] == 255))) { E.knob[d][b] = k[b]; moved = 1; }
            if (t < 0) t = -t;
            if (t >= EB_TOUCH) hand = 1;
            if (t > most) { most = t; band = b; }
        }
        if (hand) memcpy(E.ref[d], k, sizeof k);
    }
    if (band == EQ600_LOW || band == EQ600_HI) { int e = band == EQ600_LOW ? EQC_LOW : EQC_HIGH; if (e != E.edge) { E.edge = e; moved = 1; } }
    if (iso != E.iso) { E.iso = iso; moved = 1; }
    return moved;
}
static void stand(void)                          /* on the style that counts for these decks; OWN with its borders in hand */
{
    E.cur = xrr_mixer_eq(e_first()); E.refused = 0; E.own = E.cur == EQP_CUSTOM && e_on(EQP_CUSTOM);
    own_places();
}
static void page_open(void)
{
    memset(&E, 0, sizeof E);
    E.who = e_same() ? EQ_BOTH : 1 << e_deck; E.edge = e_edge;
    look(); stand();
}
static void settle(void) { if (E.wait) take(EQP_CUSTOM); }
static void page_close(void) { settle(); e_deck = e_first(); e_edge = E.edge; }
static int page_tick(long now)
{
    int n = look();
    if (E.wait) { if (E.since < 0) E.since = now; else if (now - E.since >= E.wait) { settle(); n = 1; } }
    return n;
}
static int page_turn(int d, int fast)
{
    int p[EQP_N], n = xrr_mixer_eq_styles(p), i = 0, was = E.refused;
    (void)fast; E.refused = 0;
    if (E.own) {
        int to = E.k[E.edge] + d;
        if (to < 0 || to >= eqc_count(E.edge)) return was;
        if (set_club()) { E.refused = 2; return 1; }
        E.k[E.edge] = to; eqc_middle(E.k);
        if (e_on(EQP_CUSTOM)) { E.wait = EB_REST; E.since = -1; }
        return 1;
    }
    while (i < n - 1 && p[i] != E.cur) i++;
    i += d;
    if (i < 0 || i >= n) return was;             /* it stops at the ends */
    E.cur = p[i];
    if (E.cur == EQP_CUSTOM) own_places();
    return 1;
}
static int page_push(void)
{
    if (e_on(E.cur) && E.cur != EQP_STOCK) { settle(); take(EQP_STOCK); return 1; }      /* the one push back; the cursor stays, so the next push compares */
    if (E.cur == EQP_STOCK && e_on(EQP_STOCK)) {                      /* back to what it was before */
        int back = e_mine[e_first()];
        if (!back) return 0;
        E.cur = back; if (back == EQP_CUSTOM) own_places();
    }
    if (!take(E.cur) && E.cur == EQP_CUSTOM) E.own = 1;
    return 1;
}
static int page_back(void) { if (!E.own) return 0; settle(); E.own = 0; E.refused = 0; return 1; }
static int page_deck(int shift)
{
    (void)shift;
    if (!eqset_two()) return 0;
    settle();
    E.who = E.who == EQ_BOTH ? 1 : E.who == 1 ? 2 : EQ_BOTH;
    stand();
    return 1;
}
static void page_keys(const char *w[3])
{
    w[0] = E.own ? "border" : "choose";
    w[1] = !e_on(E.cur) ? "set" : E.cur != EQP_STOCK ? "stock EQ" : e_mine[e_first()] ? "last style" : NULL;
    w[2] = E.own ? "styles" : "back";
}
static const char *page_row(void) { static char t[24]; snprintf(t, sizeof t, "%s%s", EB_NAME[E.cur], e_on(E.cur) ? " ON" : ""); return t; }
const menu_page xrr_eqstyle_page = { "EQ style", page_open, page_close, page_turn, page_push, page_back, page_tick, page_keys, draw, NULL, page_deck, NULL, NULL, page_row };
