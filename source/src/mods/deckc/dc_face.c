/* dc_face.c -- ExtendRR, deck 3: the parts its screens are made of (dc_face.h). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <math.h>
#include <stdio.h>
#include "dc_face.h"
#include "dc_board.h"
#include "../decks/deck_scene.h"
#include "../cdjview/cdjview_file.h"
#include "../keep/keep_sign.h"

const char *desk_knob(const struct desk_deck *d, int e)
{
    static const char *const K[4][3] = { { "HI 1", "MID 1", "LOW 1" }, { "HI 2", "MID 2", "LOW 2" }, { "MIC EQ HI", "", "MIC EQ LOW" }, { "", "", "" } };
    if (d->n > 2 && !d->mine && d->knob) return d->knob == 1 && e == DESK_LOW ? "MIC EQ LOW" : "";
    return K[d->n < 3 || d->mine ? desk_side(d->n) : d->n == 3 ? 2 : 3][e];
}
const char *desk_fader(const struct desk_deck *d) { static const char *const F[] = { "FADER 1", "FADER 2", "CROSSFADER" }; if (d->n > 2 && d->knob) return d->n > 3 ? "MIC EQ LOW" : "MIC EQ HI"; return F[d->n < 3 ? d->n - 1 : d->at ? d->at - 1 : d->one ? desk_side(d->n) : 2]; }

const char *desk_word(const struct desk_deck *d, char t[16])
{
    static const char *const W[] = { "EMPTY", "LOADING", "READY", "CUED", "", "HEADPHONES", "ON AIR", "SILENT" };
    if (d->state == DS_SOON) snprintf(t, 16, "STARTS IN %d", d->soon > 99 ? 99 : d->soon);
    else snprintf(t, 16, "%s", W[d->state <= DS_SILENT ? d->state : 0]);
    return t;
}
uint16_t face_tile(const struct desk_deck *d, uint16_t *ink)
{
    uint16_t g = xrr_deck_tile(d->n - 1, (d->known ? d->chosen : d->play == 2) ? TILE_PLAYS : d->play && (!d->rest || d->state == DS_AIR) ? TILE_USE : TILE_OTHER, ink);
    if (d->rest && d->state != DS_AIR) *ink = T_DIM;
    return g;
}

void face_cell(struct cv *v, int x, int y, int w, int h, uint16_t g)
{
    cv_rect(v, x + 1, y + 1, w - 2, h - 2, g);
    cv_rect(v, x + 2, y, w - 4, 1, F_FRAME); cv_rect(v, x + 2, y + h - 1, w - 4, 1, F_FRAME); cv_rect(v, x, y + 2, 1, h - 4, F_FRAME); cv_rect(v, x + w - 1, y + 2, 1, h - 4, F_FRAME);
    for (int i = 0; i < 4; i++) cv_rect(v, i & 1 ? x + w - 2 : x + 1, i & 2 ? y + h - 2 : y + 1, 1, 1, F_FRAME);
}
void face_tab(struct cv *v, int x, int y, int w, int h, const struct desk_deck *d)
{
    char t[2] = { (char)('0' + d->n), 0 }; uint16_t ink, g = face_tile(d, &ink), c = ink == T_TEXT ? T_TEXT : F_LIFT;
    cv_rect(v, x, y, w, h, g);
    if (d->chosen) cv_chosen(v, x, y, w, h);
    else if (d->hand) { cv_rect(v, x, y, w, 2, c); cv_rect(v, x, y + h - 2, w, 2, c); cv_rect(v, x, y, 2, h, c); cv_rect(v, x + w - 2, y, 2, h, c); }
    cv_text_mid(v, x, y, w, h, t, h < 32 ? T_M : T_KEY, ink);
}
void face_outline(struct cv *v, int x, int y, int w, int h, uint16_t c) { cv_rect(v, x, y, w, 2, c); cv_rect(v, x, y + h - 2, w, 2, c); cv_rect(v, x, y, 2, h, c); cv_rect(v, x + w - 2, y, 2, h, c); }
void face_fill(void *v, int x, int y, int w, int h, uint16_t c) { cv_rect(v, x, y, w, h, c); }
/* Its fader does nothing yet: it first has to go to the value that is heard, which for a new song on an extra deck is all the way down. A small fader and an
 * arrow the way to go, before the title, quiet, for as long as it is so ("it took me a sec to work out what had happened"). A knob: its ring */
#define WAITS_W 23                       /* and 4 of them before the next sign */
static int waits(const struct desk_deck *d) { return d->fader.there && d->fader.pick == 1 && d->state != DS_EMPTY && d->state != DS_LOADS; }
static void waits_sign(struct cv *v, int x, int y, const struct desk_deck *d)          /* 16 x 16 */
{
    const int down = d->fader.now <= d->fader.real;
    if (d->knob) { cv_frame(v, x, y + 3, 9, 9, T_WARN); cv_rect(v, x + 4, y + 3, 1, 5, T_WARN); face_arrow(v, down ? x + 11 : x + 15, y + 8, down ? 3 : 1, 5, T_WARN); return; }
    cv_rect(v, x + 3, y, 2, 16, T_EDGE); cv_rect(v, x, down ? y + 3 : y + 10, 8, 3, T_WARN);
    cv_rect(v, x + 12, y + 4, 2, 8, T_WARN); face_arrow(v, x + 13, down ? y + 14 : y + 1, down ? 2 : 0, 5, T_WARN);
}
int face_waits(struct cv *v, int x, int y, const struct desk_deck *d) { if (!waits(d)) return 0; waits_sign(v, x, y, d); return WAITS_W; }
void face_title(struct cv *v, int x, int y, int w, int h, const struct desk_deck *d)
{
    char s[72]; int f = h > 28 ? T_M : T_S;
    cv_rect(v, x, y, w, h, d->red ? T_END : d->hand ? F_LIFT : d->rest ? F_DIM : F_NAVY);
    if (w > 90) { const int by = face_waits(v, x + 6, y + (h - 16) / 2, d); x += by; w -= by; }
    if (d->kept) { ks_disk(v, face_fill, x + 7, y + (h - UI_DISK) / 2, d->kept, T_TEXT, T_EDGE, T_WARN, T_END); x += UI_DISK + 5; w -= UI_DISK + 5; }
    const int right = cdjv_file_chip(v, x + w, y + (h - 17) / 2, 17, d->flac);
    if (d->flac) w = cdjv_file_room(1, w);
    if (cv_fit(s, sizeof s, d->title, 200, f, w - 14) >= 0 && strcmp(s, "..")) cv_text(v, x + 7, y + (h - cv_text_h(f)) / 2, s, f, d->rest && !d->red && d->state != DS_AIR ? T_DIM : T_TEXT);        /* what the room hears is never dim, whoever has the hands */
    (void)right;
}
int face_state(struct cv *v, int right, int y, int h, const struct desk_deck *d)
{
    char t[16]; int w = cv_text_w(desk_word(d, t), T_CHIP) + 14, x = right - w; uint16_t c = d->state == DS_AIR ? T_AIR : F_FRAME;
    if (!v) return x;
    if (d->state == DS_AIR) cv_rect(v, x, y, w, h, T_END); else cv_rect(v, x, y, w, h, d->state == DS_LOADS ? T_BG : F_REST);
    if (d->state == DS_LOADS) cv_rect(v, x, y, w * (d->load > 100 ? 100 : d->load) / 100, h, T_EDGE);
    cv_frame(v, x, y, w, h, c);
    cv_text_mid(v, x, y, w, h, t, T_CHIP, d->state == DS_EMPTY || d->state == DS_SILENT ? T_DIM : T_TEXT);
    return x;
}
void face_play(struct cv *v, int x, int y, int play)
{
    if (play == 2) for (int i = 0; i < 12; i++) cv_rect(v, x + i, y + i / 2, 1, 14 - 2 * (i / 2), T_OK);
    if (play == 1) { cv_rect(v, x, y, 4, 14, T_WARN); cv_rect(v, x + 8, y, 4, 14, T_WARN); }
}
void face_phones(struct cv *v, int x, int y, uint16_t c) { for (int j = 0; j < 14; j++) for (int i = 0; i < 16; i++) if (DK_PHONES[j] & 0x8000 >> i) cv_rect(v, x + i, y + j, 1, 1, c); }
void face_cue(struct cv *v, int x, int y, const struct desk_deck *d) { face_phones(v, x, y, d->cue == 1 ? T_OK : T_EDGE); }
int face_time(struct cv *v, int x, int y, int f, const struct desk_deck *d)          /* the minus has its place whether it is there or not: TIME MODE moves no digit */
{
    const int small = f == T_S || f == T_M, sign = small ? 5 : 8, x0 = x; x += sign + (small ? 2 : 3);
    char t[3] = { '.', d->tenth ? d->tenth : '0', 0 }; int low = f == T_BIG ? T_LOW : T_S, w = cv_text_w(d->time, f) + 1;
    /* the last 30 s as in CDJ View: red digits, white on red with the title's flash; amber while it stands there */
    int end = d->play && d->last; uint16_t c = !d->play ? T_DIM : !end || d->red ? T_TEXT : d->play == 2 ? T_MEM : T_WARN;
    if (v && d->red) cv_rect(v, x0 - 2, y - 2, x - x0 + w + (d->tenth ? cv_text_w(t, low) : 0) + 4, cv_text_h(f) + 4, T_END);
    if (v && d->left) cv_rect(v, x0, y + cv_text_h(f) / 2 - 1, sign, small ? 2 : 3, c);
    if (v) cv_text(v, x, y, d->time, f, c);
    x += w;
    if (d->tenth) { if (v) cv_text(v, x, y + cv_text_h(f) - cv_text_h(low), t, low, end ? c : T_DIM); x += cv_text_w(t, low); }
    return x;
}
/* as the stock one: a grey frame with the BPM; the tempo master's is amber and says so */
void face_bpm(struct cv *v, int x, int y, int w, int h, int f, const struct desk_deck *d)
{
    int low = h > 34 ? 14 : 0; uint16_t c = d->master ? T_MASTER : F_FRAME;
    face_cell(v, x, y, w, h, T_BG); if (d->master) cv_frame(v, x, y, w, h, c);
    cv_text_mid(v, x, y, w, h - low, d->bpm[0] ? d->bpm : "---.-", f, d->master ? T_MASTER : T_TEXT);
    if (!low) return;
    if (d->master) cv_rect(v, x + 1, y + h - low, w - 2, low - 1, T_MASTER);
    cv_text_mid(v, x, y + h - low, w, low, d->master ? "MASTER" : "BPM", T_CHIP, d->master ? T_INK : T_DIM);
}
void face_arrow(struct cv *v, int x, int y, int dir, int size, uint16_t c)
{
    for (int i = 0; i < size; i++) {
        int n = i + 1;                   /* half of it, so many pixels behind the point */
        if (dir == 0) cv_rect(v, x - n, y + i, 2 * n, 1, c); else if (dir == 2) cv_rect(v, x - n, y - i, 2 * n, 1, c);
        else if (dir == 1) cv_rect(v, x - i, y - n, 1, 2 * n, c); else cv_rect(v, x + i, y - n, 1, 2 * n, c);
    }
}

/* White and full is what a deck has: what is heard. An empty outline in amber is where the control on the unit stands, on the deck in hand only and only
 * until the two meet (the ghost faders of other DJ software are the same idea) */
/* ------------------------------ beside the decks ------------------------------ */
/* What the hand needs while it is on deck 3: its volume and EQ, and its headphones CUE. Only where nothing else is said: one thing at a time */
static const char *eq_is(const struct desk_deck *d) { const int r = desk_side(d->n); if (d->knob) return d->knob == 1 ? "MIC EQ: HI = VOLUME, LOW = BASS" : d->n > 3 ? "MIC EQ LOW = VOLUME" : "MIC EQ HI = VOLUME"; return !d->mine ? "EQ: MIC HI, LOW" : d->one ? r ? "FADER 2, EQ 2, TRIM 2" : "FADER 1, EQ 1, TRIM 1" : r ? "EQ 2, TRIM 2" : "EQ 1, TRIM 1"; }
static const char *cue_is(const struct desk_deck *d) { return !d->mine && !d->knob ? "" : desk_side(d->n) ? "PHONES: CUE 2" : "PHONES: CUE 1"; }
static void stands_at(struct cv *v, int x, int y, const struct desk_ctl *k)
{
    if (k->pick == 1) for (int i = 0; i < 2; i++) cv_frame(v, x + i, y + i, 7 - 2 * i, 15 - 2 * i, T_WARN);
}
void face_small(struct cv *v, int x, int y, int w, const struct desk_deck *d)
{
    static const char *const N[] = { "HI", "MID", "LOW" }; int cell = 38, fx = x + 3 * cell + 8, fw = w - 3 * cell - 8 - 26;
    cv_rect(v, x, y, w, 32, T_BG);
    const int mic = d->n > 2 && d->hand && !d->mine && !d->knob; const char *f = desk_fader(d); if (cv_text_w(f, T_CHIP) > fw + 26) f = !d->knob ? "X-FADER" : d->n > 3 ? "MIC LOW" : "MIC HI";          /* a column with four decks */
    if (mic) cv_text(v, x, y + 1, eq_is(d), T_CHIP, d->eq[0].there ? T_TEXT : T_EDGE);           /* which knobs of the unit, in the same order */
    for (int i = 0; i < 3; i++) {
        const struct desk_ctl *k = &d->eq[i]; int bx = x + i * cell, m = bx + 16, at = bx + 1 + 30 * k->now / 1000;
        if (!mic) cv_text(v, bx, y + 1, N[i], T_CHIP, k->there ? T_TEXT : T_EDGE);
        cv_rect(v, bx, y + 18, 32, 8, F_REST); cv_rect(v, m, y + 16, 1, 12, T_EDGE);
        if (!k->there) continue;
        cv_rect(v, at < m ? at : m, y + 20, at < m ? m - at : at - m, 4, F_FRAME); cv_rect(v, at - 1, y + 17, 3, 10, k->pick == 2 ? T_EDGE : T_TEXT);
        stands_at(v, bx + 25 * k->real / 1000, y + 15, k);
    }
    int l = fw * d->level / 1000, k = fw * d->fader.now / 1000;
    cv_text(v, fx, y + 1, f, T_CHIP, T_TEXT); cv_rect(v, fx, y + 18, fw, 8, F_REST); cv_rect(v, fx, y + 20, l, 4, T_AIR);
    cv_rect(v, fx + (k > fw - 3 ? fw - 3 : k), y + 16, 3, 12, d->fader.pick == 2 ? T_EDGE : T_TEXT);
    stands_at(v, fx + (fw - 7) * d->fader.real / 1000, y + 15, &d->fader);
    face_cue(v, x + w - 17, y + 15, d);
}
/* What the room gets of a deck, red, as high as it is loud. Where a fader is up and the room hears nothing all the same: how far it is up, grey */
void face_level(struct cv *v, int x, int y, int w, int h, const struct desk_deck *d)
{
    const int l = h * d->level / 1000, f = d->level > 0 || !d->play || !d->fader.there ? 0 : h * d->fader.now / 1000;
    cv_rect(v, x, y, w, h, F_REST);
    if (l > 0 || d->level > 0) cv_rect(v, x, y + h - (l ? l : 1), w, l ? l : 1, T_AIR); else if (f > 0) cv_rect(v, x, y + h - f, w, f, T_EDGE);
}
/* STACKED has no room for that line: a channel of the mixer in small, under the deck's number: HI, MID, LOW, and apart from them the fader */
void face_strip(struct cv *v, int x, int y, int h, const struct desk_deck *d)
{
    uint16_t ink, g = face_tile(d, &ink), off = cv_mix(g, ink, 90);
    for (int i = 0; i < 4; i++) {
        const struct desk_ctl *k = i == 3 ? &d->fader : &d->eq[i]; const int bx = x + i * 8 + (i == 3 ? 2 : 0), at = y + h - 3 - (h - 3) * k->now / 1000, from = i == 3 ? y + h : y + h / 2;
        cv_rect(v, bx + 2, y, 1, h, off); if (!k->there) continue;
        cv_rect(v, bx + 1, at < from ? at : from, 3, at < from ? from - at : at - from, ink); cv_rect(v, bx - 1, at, 7, 3, ink);
        if (k->pick == 1) { const int ry = y + h - 7 - (h - 7) * k->real / 1000; cv_frame(v, bx - 1, ry, 7, 7, ink); cv_frame(v, bx, ry + 1, 5, 5, T_WARN); cv_rect(v, bx + 1, ry + 2, 3, 3, g); }
    }
}
#define NARROW(w) ((w) < 700)                    /* the strip on the stock screen, the one line over a list */
int face_sign(struct cv *v, int x, int y, int h, int f, int narrow, const struct desk *k)
{
    char t[24]; const int in = desk_in_hand(k), three = k->left && in > 2, both = k->decks > 3 && k->side, side = (three || both) && desk_side(in);          /* with 4 decks either side may be the one that is spoken of */
    if (k->left) snprintf(t, sizeof t, "DECK %d", three || both ? in : k->left); else snprintf(t, sizeof t, "3");
    const int w = cv_text_w(t, f) + 14;
    if (v) { cv_rect(v, x, y, w, h, three ? F_LIGHT : F_REST); if (!three) cv_frame(v, x, y, w, h, F_LINE); cv_text_mid(v, x, y, w, h, t, f, three ? T_INK : T_TEXT); }
    if (!k->left) return w;
    snprintf(t, sizeof t, "%s%s", side ? "RIGHT" : "LEFT", narrow ? "" : " SIDE");          /* small, beside it: which hand has it */
    if (v) cv_text(v, x + w + 7, y + (h - cv_text_h(T_CHIP)) / 2, t, T_CHIP, T_TEXT);
    return w + 7 + cv_text_w(t, T_CHIP);
}
int face_next_w(int w, int h, int left) { struct desk k; memset(&k, 0, sizeof k); k.left = (uint8_t)left; return w - face_sign(NULL, 0, 0, h, h > 20 ? T_M : T_S, NARROW(w), &k) - 24; }
void face_brief(char *o, unsigned n, const char *t)
{
    static const char *const W[][2] = {
        { " ran short of sound", " ran short" }, { " in the sound", "" }, { "The sound came close to a gap", "Close to a gap" }, { "Deck 3 could not keep up", "Could not keep up" },
        { ": the room hears Deck 3", ": into the mix" }, { "the room will hear PLAY", "the room hears PLAY" }, { "Nobody hears it. ", "" },
        { "Not now: ", "" }, { "this song to deck", "to deck" }, { "To mix: CROSSFADER CURVE", "CROSSFADER CURVE" }, { "First: MASTER TEMPO", "MASTER TEMPO" },
        { "stopped. Press MASTER on deck", "stopped. Press MASTER on" }, { " stopped. VINYL, then MASTER on deck", ": VINYL, then MASTER on" }, { ", then PLAY", ", PLAY" },
        { " restarts it", ": again" }, { "MASTER TEMPO of deck 1 was late", "Deck 1 was late" }, { "MASTER TEMPO of deck 2 was late", "Deck 2 was late" },
    };
    unsigned i = 0;
    while (*t && i + 1 < n) {
        const char *to = NULL; unsigned l = 0;
        for (unsigned k = 0; !to && k < sizeof W / sizeof *W; k++) if (!strncmp(t, W[k][0], l = (unsigned)strlen(W[k][0]))) to = W[k][1];
        if (!to) { o[i++] = *t++; continue; }
        t += l; while (*to && i + 1 < n) o[i++] = *to++;
    }
    o[i] = 0;
}
/* the sentence, in full or, where that has no room, brief; a size larger while it asks for a hand and that fits. y: for T_S. -> how wide it is */
static int sentence(struct cv *v, int x, int y, int room, const struct desk *k, const char *say, uint16_t c, int may)
{
    char t[72]; int w = cv_text_w(say, T_S), big;
    if (w > room) { face_brief(t, sizeof t, say); say = t; w = cv_text_w(say, T_S); }
    big = may && k->care && cv_text_w(say, T_M) <= room; if (big) w = cv_text_w(say, T_M);
    cv_text(v, x, y - big, say, big ? T_M : T_S, c);
    return w;
}
/* While the hands are on deck 3 and nothing is to be said: its EQ or its CUE, if there is room between x and r. -> its left edge */
static int hint(struct cv *v, int x, int r, int y, int h, const struct desk *k, const char *t, uint16_t c)
{
    int w = cv_text_w(t, T_CHIP);
    if (!*t || !k->left || desk_in_hand(k) < 3 || r - w < x + 14) return r;
    cv_text(v, r - w, y + (h - cv_text_h(T_CHIP)) / 2, t, T_CHIP, c);
    return r - w - 18;
}
/* On the stock screen and over a list no deck's own picture says that it sounds without being in the hands: so it stands at the end of the line. -> where the words end */
static int rest_sign(struct cv *v, int r, int y, int h, const struct desk *k)
{
    char t[20]; if (!k->rest.deck || k->care) return r;          /* a warning needs all of the line */
    snprintf(t, sizeof t, "%d ON AIR %d %%", k->rest.deck, k->rest.pct > 100 ? 100 : k->rest.pct); int w = cv_text_w(t, T_CHIP) + 10;
    cv_rect(v, r - w, y, w, h, T_END); cv_frame(v, r - w, y, w, h, T_AIR); cv_text_mid(v, r - w, y, w, h, t, T_CHIP, T_TEXT);
    return r - w;
}
/* MOVE TO MATCH, after the hands changed deck: a box for each control that stands elsewhere, with the way and the goal. One that is back is dim and keeps
 * its place, so nothing moves while one after the other is worked off; one that a hand moves without effect is filled. v NULL: only how wide it is */
static int edit_box(struct cv *v, int x, int y, int h, const struct desk_move *m, int brief, int f)          /* f: the letters of both words */
{
    const char *n = brief && m->what == DM_CROSS ? "X-FADER" : board_move_name(m->what);
    const int nw = cv_text_w(n, f), w = 24 + nw + 5 + cv_text_w(m->to, f) + 6;
    if (!v) return w;
    const uint16_t ink = m->stir ? T_INK : m->done ? T_DIM : T_TEXT; const int side = m->what == DM_CROSS || m->what < DM_FADER, up = m->up, cx = x + 12, cy = y + h / 2;
    cv_rect(v, x, y, w, h, m->stir ? T_WARN : T_BG); cv_frame(v, x, y, w, h, m->stir ? T_WARN : F_LINE);
    if (!m->done) face_arrow(v, side ? up ? cx + 4 : cx - 4 : cx, side ? cy : up ? cy - 4 : cy + 4, side ? up ? 1 : 3 : up ? 0 : 2, 7, m->stir ? T_INK : T_WARN);
    cv_text(v, x + 24, y + (h - cv_text_h(f)) / 2, n, f, ink); cv_text(v, x + 24 + nw + 5, y + (h - cv_text_h(f)) / 2, m->to, f, ink);
    return w;
}
/* Its line up to end: whose the hands are, the boxes, and the next step if that has room */
static void to_edit(struct cv *v, int x, int y, int end, int h, const struct desk *k)
{
    const struct desk_moves *s = &k->set; const int f = T_S, lf = h > 20 ? T_S : T_CHIP; char t[72], next[72]; int n = s->n, brief = 0, bf = lf, all = 0;
    snprintf(t, sizeof t, "DECK %d", s->deck ? s->deck : k->left); int w = cv_text_w(t, f) + 20; cv_rect(v, x, y, w, h, F_LIGHT); cv_text_mid(v, x, y, w, h, t, f, T_INK); x += w + 8;
    cv_text(v, x, y + (h - cv_text_h(lf)) / 2, FACE_EDIT, lf, T_WARN); x += cv_text_w(FACE_EDIT, lf) + 8;
    face_brief(next, sizeof next, k->next); const int more = next[0] ? 44 + cv_text_w(next, f) : 0;
    for (int i = 0; i < n; i++) all += edit_box(NULL, 0, 0, h, &s->m[i], 0, bf) + 4;
    if (all + more > end - x) bf = T_CHIP;          /* the large letters only where all of them have room, and the next step too */
    for (;; brief ? n-- : (brief = 1)) { all = n < s->n ? 26 : 0; for (int i = 0; i < n; i++) all += edit_box(NULL, 0, 0, h, &s->m[i], brief, bf) + 4; if (n <= 1 || all <= end - x) break; }
    for (int i = 0; i < n; i++) x += edit_box(v, x, y, h, &s->m[i], brief, bf) + 4;
    if (n < s->n) { snprintf(t, sizeof t, "+%d", s->n - n); cv_text(v, x, y + (h - cv_text_h(T_CHIP)) / 2, t, T_CHIP, T_WARN); return; }
    if (next[0] && cv_text_w(next, T_S) <= end - x - 26) {
        face_arrow(v, x + 12, y + h / 2, 1, 5, T_TEXT); cv_text(v, x + 18, y + (h - cv_text_h(T_S)) / 2, next, T_S, T_TEXT); x += 18 + cv_text_w(next, T_S);
    }
    hint(v, x, hint(v, x, end - 6, y, h, k, eq_is(desk_ours(k)), T_DIM), y, h, k, cue_is(desk_ours(k)), T_DIM);
}
void face_next(struct cv *v, int x, int y, int w, int h, const struct desk *k)
{
    cv_rect(v, x, y, w, h, F_REST);
    const int end = NARROW(w) ? rest_sign(v, x + w, y, h, k) : x + w; if (!k->care && k->set.n) { to_edit(v, x, y, end, h, k); return; }
    int s = face_sign(v, x, y, h, h > 20 ? T_M : T_S, NARROW(w), k); const char *say = k->next; char t[72]; uint16_t c = k->care ? T_WARN : T_TEXT;
    if (!NARROW(w) && k->left == 3 && k->jog) { const char *j = k->jog == 1 ? "VINYL" : "CDJ"; int jw = cv_text_w(j, T_CHIP); cv_text(v, x + s + 18, y + (h - cv_text_h(T_CHIP)) / 2, j, T_CHIP, T_TEXT); s += jw + 18; }          /* the wheel: its light is busy with something else */
    if (end < x + w) {         /* the next step if it has room beside that, else how to get that deck */
        face_brief(t, sizeof t, say);
        if (!t[0] && k->rest.lies) { snprintf(t, sizeof t, "VINYL takes deck %d", k->rest.deck); c = T_WARN; }
        say = t; if (cv_text_w(t, T_S) > end - x - s - 24) { snprintf(t, sizeof t, "VINYL takes deck %d", k->rest.deck); say = t; if (k->rest.lies) c = T_WARN; }
    }
    if (!say[0]) { const int l = x + s; hint(v, l, hint(v, l, end - 6, y, h, k, cue_is(desk_ours(k)), T_DIM), y, h, k, eq_is(desk_ours(k)), T_DIM); return; }
    if (!k->care) face_arrow(v, x + s + 14, y + h / 2, 1, 5, T_TEXT);
    (void)sentence(v, x + s + 20, y + (h - cv_text_h(T_S)) / 2, end - x - s - 24, k, say, c, h > 20);
}
/* The large words of the row are the deck of the lit box. Below them is what helps now, else what deck 3's volume and EQ are under this hand */
const char *left_what(const struct desk *k)
{
    if (k->care || k->next[0]) return k->next;
    if (desk_in_hand(k) > 2) return eq_is(desk_ours(k));
    const int in = desk_in_hand(k); const struct desk_ctl *const f = in == 2 ? &k->back_2[4] : &k->back[4];
    if ((in == 1 || in == 2) && f->pick) return f->now > f->real ? in == 2 ? "FADER 2: raise it to the level of deck 2" : "FADER 1: raise it to the level of deck 1" : in == 2 ? "FADER 2: lower it to the level of deck 2" : "FADER 1: lower it to the level of deck 1";
    return "";
}
/* beside the large words, small: the side that works the chosen deck. With deck 2 chosen the left side can still be deck 3's */
void side_what(char *o, unsigned n, const struct desk *k, int chosen)
{
    if (chosen == 2 && k->left > 2) snprintf(o, n, "LEFT SIDE: DECK %d", k->left); else snprintf(o, n, "%s SIDE", chosen & 1 ? "LEFT" : "RIGHT");
}
void face_row(struct cv *v, int x, int y, int w, int h, const struct desk *k)
{
    int n = desk_decks(k), chosen = desk_in_hand(k), bw = NARROW(w) ? 42 : h + 8, at = x + 8 + n * (bw + 6) + 8; char t[48];
    cv_rect(v, x, y, w, h, F_REST);
    for (int i = 1; i <= n; i++) {
        char c[2] = { (char)('0' + i), 0 }; int on = i == chosen, bx = x + 8 + (i - 1) * (bw + 6);
        cv_rect(v, bx, y + 3, bw, h - 6, on ? F_LIGHT : T_BG); cv_frame(v, bx, y + 3, bw, h - 6, on ? F_LIGHT : F_LINE); cv_text_mid(v, bx, y + 3, bw, h - 6, c, T_KEY, on ? T_INK : T_DIM);
    }
    snprintf(t, sizeof t, "DECK %d", chosen);
    int f = cv_text_w(t, T_KEY) <= x + w - at - 6 ? T_KEY : T_M;
    const char *say = left_what(k); char up[72]; unsigned c = 0; int caps = 0;          /* a low row: in capitals, for nothing hangs below them, and that is the air between the two lines */
    if (h <= 50) { for (; say[c] && c + 1 < sizeof up; c++) up[c] = say[c] >= 'a' && say[c] <= 'z' ? (char)(say[c] - 32) : say[c]; up[c] = 0; caps = cv_text_w(up, T_S) <= x + w - at - 4; if (caps) say = up; }
    int ty = y + (h > 50 ? 4 : 1), sy = y + h - cv_text_h(T_S) - (caps ? 2 : 5);          /* what hangs below the line stays in the row: p, y, g */
    if (!say[0]) ty = y + (h - cv_text_h(f)) / 2;
    cv_text(v, at, ty, t, f, T_TEXT);
    const int sx = at + cv_text_w(t, f) + 12;
    side_what(t, sizeof t, k, chosen); if (cv_text_w(t, T_S) <= x + w - sx - 4) cv_text(v, sx, ty + cv_text_h(f) - cv_text_h(T_S) - 2, t, T_S, T_DIM);
    if (say[0]) (void)sentence(v, at, sy, x + w - at - 4, k, say, k->care ? T_WARN : T_TEXT, 0);
}
