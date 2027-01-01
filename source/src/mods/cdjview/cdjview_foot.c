/* cdjview_foot.c -- ExtendRR: CDJ View, the line at the foot of the screen.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * On the left which Color FX and which Beat FX is set, on or off; the one that is on stands lit on its own ground. From the right the set's clock, the recording, AUTO PLAY while it is on and, for as long as it is up, a
 * readout in its place.
 * While they are open the quick settings stand there instead (cdjview_quick.c has what is in them): the chosen one with its value on
 * white, and beside it in words what BEAT < >, PUSH, turning and BACK do now.
 * On a picture that is not ours (VJ View) they are a small panel at the right, a row for each, and the picture goes on behind it.
 */
#include "cdjview_int.h"

#define SET_SOON 600                       /* the last ten minutes of the set are amber, over time is red */
static void clock_text(char *p, uint32_t s)                     /* m:ss, h:mm:ss */
{
    if (s >= 360000) s = 359999;
    if (s >= 3600) { p = put_num(p, s / 3600, 1); *p++ = ':'; s %= 3600; p = put_num(p, s / 60, 2); } else p = put_num(p, s / 60, 1);
    *p++ = ':'; put_num(p, s % 60, 2);
}
static volatile int g_end;                 /* nothing at the right end */
int xrr_cdjview_foot_end(void) { return g_end; }
static char g_runs[20]; static volatile int g_run;      /* the view's thread writes, another one reads: a word that is half old for one picture */
int xrr_cdjview_foot_fx(char *o, size_t cap) { if (!g_run || !cap) return 0; size_t i = 0; for (; i + 1 < cap && i + 1 < sizeof g_runs && g_runs[i]; i++) o[i] = g_runs[i]; o[i] = 0; return i > 0; }
void foot_resolve(const struct cdjv_state *s, struct foot_view *v)
{
    static const char *const WHO[] = { "", "DECK 1  ", "DECK 2  ", "DECK 1 + 2  " };
    memset(v, 0, sizeof *v);
    if (s->quick.n) { v->quick = s->quick; return; }
    v->have = (uint8_t)(s->have & 15); v->lent = s->foot_lent != 0;
    if (s->have & CDJV_FX_NAME) copy_text(v->name, sizeof v->name, s->fx_name, sizeof s->fx_name);
    if ((v->color = (s->have & CDJV_CFX) != 0)) copy_text(v->cfx, sizeof v->cfx, s->cfx_name, sizeof s->cfx_name);
    for (char *p = v->name; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);       /* as the player writes them, ours too */
    if (s->have & CDJV_FX_CH) copy_text(v->ch, sizeof v->ch, s->fx_ch, sizeof s->fx_ch);
    if (s->have & CDJV_FX_VALUE) copy_text(v->value, sizeof v->value, s->fx_value, sizeof s->fx_value);
    v->on = s->have & CDJV_FX_ON && s->fx_on;
    const char *runs = v->on && v->name[0] ? v->name : v->color && v->cfx[0] ? v->cfx : ""; copy_text(g_runs, sizeof g_runs, runs, sizeof v->name); g_run = runs[0] != 0;
    if (s->readout[0]) {
        v->who = s->readout_deck & 3;
        copy_text(v->note, sizeof v->note, WHO[v->who], 13);
        size_t n = strlen(v->note); copy_text(v->note + n, sizeof v->note - n, s->readout, sizeof s->readout);
        for (char *p = v->note; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);      /* this line has no small letters: 330 ms was 330 */
    }
    if (s->have & CDJV_SET) {
        uint32_t over = s->set_len_s && s->set_s > s->set_len_s;
        v->set[0] = over ? '+' : s->set_len_s ? '-' : ' ';
        clock_text(v->set + 1, over ? s->set_s - s->set_len_s : s->set_len_s ? s->set_len_s - s->set_s : s->set_s);
        v->late = (uint8_t)(over ? 2 : s->set_len_s && s->set_len_s - s->set_s <= SET_SOON);
    }
    if (s->have & CDJV_REC) { v->rec = 1; clock_text(v->rec_t, s->rec_s); }
    v->autoplay = s->autoplay != 0;
    g_end = !v->autoplay && !v->rec && !v->set[0];
}

/* ---------------------------- the quick settings -------------------------- */
#define T_ROW   CDJV_RGB(44, 50, 68)       /* not the Beat FX line's ground: one sees that it is another line */
#define T_FAINT CDJV_RGB(84, 90, 104)      /* the grey, on white */
enum { PAD = 7 };
/* One setting at a time, and in words what each key does now: whoever opened it by accident reads how to go on and how to leave */

static const char *value(const struct cdjv_quick *q, int i) { return q->row[i].kind == CDJV_Q_VALUE ? q->row[i].value : q->row[i].kind == CDJV_Q_ON ? "ON" : "OFF"; }
static void quick_draw(struct cv *v, const struct cdjv_rect *r, const struct cdjv_quick *q)
{
    int at = q->at < q->n && q->at < CDJV_QUICK ? q->at : 0, x = r->x + 4, y = r->y + (r->h - cv_text_h(T_CHIP)) / 2, ends = r->x + r->w - 10;
    enum { KEYS = 3 }; const char *KEY[] = { "TURN: change", "PUSH: next setting", "BACK: back" };
    int own = 3 * PAD + cv_text_w(q->row[at].label, T_CHIP) + cv_text_w(value(q, at), T_S), gap = ends - x - own;
    cv_rect(v, r->x, r->y, r->w, r->h, T_ROW);
    cv_rect(v, x, r->y + 1, own, r->h - 2, T_TEXT);
    cv_text(v, cv_text(v, x + PAD, y, q->row[at].label, T_CHIP, T_FAINT) + PAD, r->y + (r->h - cv_text_h(T_S)) / 2, value(q, at), T_S, T_INK);
    for (int i = 0; i < KEYS; i++) gap -= cv_text_w(KEY[i], T_S) + 1;                       /* T_CHIP has no small letters */
    if (gap < 8 * KEYS) { gap += cv_text_w(KEY[1], T_S); KEY[1] = "PUSH: next"; gap -= cv_text_w(KEY[1], T_S); }      /* a long name with a long value */
    gap = gap / KEYS > 26 ? 26 : gap / KEYS < 8 ? 8 : gap / KEYS; x += own;
    for (int i = 0; i < KEYS; i++) x = cv_text(v, x + gap, r->y + (r->h - cv_text_h(T_S)) / 2, KEY[i], T_S, T_TEXT);
}

/* ------------------------------- the effects ------------------------------ */
#define T_SET cv_mix(T_PANEL, T_TEXT, 176)  /* set, but not on: read easily, and still far from lit */
static int effect(struct cv *v, int x, int y, const char *label, const char *name, int on, const char *a, const char *b)       /* -> where it ends; v NULL = measure */
{
    const char *const W[] = { label, name, a, b }; int end = x, n = 0, gap = strlen(label) > 5 ? 12 : 8;      /* COLOR and BEAT: closer */
    for (int i = 0; i < 4; i++) if (W[i][0]) end += (n++ ? gap : 0) + cv_text_w(W[i], T_S);
    if (!v) return end;
    if (on) { cv_rect(v, x - 8, y - 4, end - x + 16, 22, cv_mix(T_PANEL, T_OK, 72)); cv_chip(v, x - 5, y - 2, 18, label, T_OK, 1); }      /* on: green = it sounds, as on the FX page */
    for (int i = 0, at = x; i < 4; i++) {
        if (!W[i][0]) continue;
        if (i || !on) cv_text(v, at, y, W[i], T_S, i == 1 ? on ? T_OK : T_SET : on ? T_TEXT : T_DIM);
        at += cv_text_w(W[i], T_S) + gap;
    }
    return end;
}
/* cut: when it does not all fit, 1 = without the Beat FX's length, 2 = nor its channel, 3 = COLOR and BEAT for short, 4 = and no AUTO PLAY. The names always stay */
static int effects(struct cv *v, int x, int y, const struct foot_view *f, int cut)
{
    if (f->color) {
        const char *t = cut > 2 ? "COLOR" : "COLOR FX";
        int end = effect(v, x, y, t, f->cfx[0] ? f->cfx : "OFF", f->cfx[0] != 0, "", ""), most = effect(NULL, x, y, t, "DUB ECHO", 0, "", "");
        if (!f->have) return end;
        x = (end > most ? end : most) + (cut > 2 ? 16 : 24);                     /* the Beat FX does not move when a COLOR FX button is pressed */
    }
    return f->have ? effect(v, x, y, cut > 2 ? "BEAT" : "BEAT FX", f->name, f->on, cut > 1 ? "" : f->ch, cut ? "" : f->value) : x;
}
static int clocks(struct cv *v, int right, int y, const struct foot_view *f, int cut)       /* -> where the first of them begins */
{
    enum { GAP = 22 }; right += GAP;
    if (f->set[0]) {
        const char *t = f->set[0] == ' ' ? f->set + 1 : f->set;
        right -= GAP + cv_text_w(t, T_S); if (v) cv_text(v, right, y, t, T_S, f->late == 2 ? T_MEM : f->late ? T_WARN : T_TEXT);
        right -= 8 + cv_text_w("SET", T_S); if (v) cv_text(v, right, y, "SET", T_S, T_DIM);
    }
    if (f->rec) {
        right -= GAP + cv_text_w(f->rec_t, T_S); if (v) cv_text(v, right, y, f->rec_t, T_S, T_TEXT);
        right -= 8 + cv_chip(v, 0, 0, 0, "REC", 0, 0); if (v) cv_chip(v, right, y - 2, 18, "REC", T_MEM, 1);
    }
    if (f->note[0]) { right -= GAP + cv_chip(v, 0, 0, 0, f->note, 0, 0); if (v) cv_chip(v, right, y - 3, 20, f->note, f->who == 1 || f->who == 2 ? deck_color(f->who - 1) : T_TEXT, 1); }
    else if (f->autoplay && cut < 4) { right -= GAP + cv_text_w("AUTO PLAY", T_S); if (v) cv_text(v, right, y, "AUTO PLAY", T_S, T_OK); }
    return right;
}
#define LENT 378                           /* what others write there begins at 386 (cdjv_foot_free), and a lit name's ground goes 8 further */
int cdjv_foot_free(const struct cdjv_state *s)
{
    struct foot_view f; foot_resolve(s, &f);
    return !f.quick.n && !f.note[0] && f.autoplay + f.rec + !!f.set[0] <= 1 && effects(NULL, 10, 0, &f, 3) <= LENT;
}

void foot_draw(struct cv *v, const struct cdjv_rect *r, const struct foot_view *f)
{
    if (f->quick.n) { quick_draw(v, r, &f->quick); return; }
    int x = r->x + 10, right = r->x + r->w - 10, y = r->y + (r->h - 14) / 2, cut = 0;
    cv_rect(v, r->x, r->y, r->w, r->h, T_PANEL);
    #define ROOM (f->lent && r->x + LENT < clocks(NULL, right, y, f, cut) - 14 ? r->x + LENT : clocks(NULL, right, y, f, cut) - 14)
    while (cut < 4 && effects(NULL, x, y, f, cut) > ROOM) cut++;
    struct cv w = *v; int end = clocks(v, right, y, f, cut) - 8;
    if (w.x1 > end) w.x1 = end;                                 /* a name of 15 letters and all the clocks: it ends before them */
    w.n = 0; effects(&w, x, y, f, cut); v->n += w.n;
}

/* ------------------------ for pictures that are not ours ------------------- */
#define BOX_W 366
#define BOX_X (CDJV_W - BOX_W - 14)
#define BOX_Y 92                           /* under both decks' red bands */
#define BOX_ROW 26
void cdjv_fx_line(const struct cdjv_state *s, struct cdjv_canvas *c, const struct cdjv_rect *r)
{
    struct foot_view f; struct cv v = { c->px, r->x, r->y, r->x + r->w, r->y + r->h, 0 };
    foot_resolve(s, &f);
    foot_draw(&v, r, &f);
}
void cdjv_quick_over(const struct cdjv_quick *q, const char *name, uint16_t *px)
{
    int n = q->n < CDJV_QUICK ? q->n : CDJV_QUICK, end = 26 + n * BOX_ROW + 6, h = end + 22, up = (BOX_ROW - cv_text_h(T_S)) / 2;
    struct cv v = { px, BOX_X, BOX_Y, BOX_X + BOX_W, BOX_Y + h, 0 };
    if (!n) return;
    for (int y = BOX_Y; y < BOX_Y + h; y++) for (int x = BOX_X; x < BOX_X + BOX_W; x++) px[y * CDJV_W + x] = (uint16_t)(px[y * CDJV_W + x] >> 3 & 0x18e3);      /* an eighth of the picture: it shines through */
    cv_text(&v, BOX_X + 12, BOX_Y + 8, name, T_CHIP, T_DIM);
    static const char *const KEY[] = { "TURN: change", "PUSH: next", "BACK: back" }; int all = 0, x = BOX_X + 10;          /* one line, in the words of CDJ View's own */
    for (int i = 0; i < 3; i++) all += cv_text_w(KEY[i], T_S);
    for (int i = 0; i < 3; i++) { cv_text(&v, x, BOX_Y + end, KEY[i], T_S, T_TEXT); x += cv_text_w(KEY[i], T_S) + (BOX_W - 20 - all) / 2; }
    for (int i = 0, y = BOX_Y + 26; i < n; i++, y += BOX_ROW) {
        int now = i == q->at, k = q->row[i].kind; const char *t = value(q, i);
        if (now) cv_rect(&v, BOX_X + 4, y, BOX_W - 8, BOX_ROW, T_TEXT);
        cv_text(&v, BOX_X + 12, y + up, q->row[i].label, T_S, now ? T_INK : T_TEXT);
        cv_text(&v, BOX_X + BOX_W - 12 - cv_text_w(t, T_S), y + up, t, T_S, now ? T_INK : k == CDJV_Q_OFF ? T_DIM : T_TEXT);
    }
}
