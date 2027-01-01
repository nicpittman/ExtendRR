/* dc_three.c -- ExtendRR, deck 3: CDJ View with three decks (dc_three.h). Draws only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Three equal decks, in every layout in the same order: 1, 2, 3 from left to right or from the top. One playhead and one beat scale for
 * the three waveforms, so the red beats stand in one line when they are in time.
 * VERTICAL: three columns. STACKED: three rows. DOUBLE: the three waveforms above, a panel for each deck below, as on the stock screen.
 * SINGLE: one deck large, the other two small below it.
 * Under all of them the same two lines: the next useful step for deck 3, and the Beat FX.
 * What the two-deck view says of a deck stands here too, by the same rules and in the same colours: in the title's bar SYNC, REV, SLIP and LOOP
 * with its length, SYNC also where the BPM's word is; the tempo slider's range beside the tempo; Q and MT; and the phase meter, at each deck and with a row for
 * every deck (../cdjview/cdjview_phase.c). SINGLE's small ones have the title's bar only, as the other deck there with two.
 * How many decks there are is a number (desk.decks, 2 to 4): the columns and rows are made from it. The words are measured for three; with four the narrow columns leave out
 * who made the song, and the tempo's range, Q and MT stand in its place.
 * With CDJV_X_CLASSIC there are no waveforms: a ring and four beats for each deck in their place (../cdjview/cdjview_classic.h), all compared with the tempo master, or the first deck that plays.
 * The cues stand on the whole song as with two decks: letters in a row above it, lines through it. That row is made of what was empty, so the large
 * waveforms are as high as ever; and a song without hot cues has the room for its peaks. In the lying ones the line under them never moves.
 * As in CDJ View everything has a record of what is on the screen, and only what differs is drawn.
 */
#include <stdio.h>
#include <string.h>
#include "dc_three.h"
#include "dc_face.h"
#include "../cdjview/cdjview_upright.h"
#include "../cdjview/cdjview_classic.h"
#include "../cdjview/cdjview_file.h"

enum { MAGIC = 0x33444b53, NEXT_Y = 434, NEXT_H = 22, FOOT_Y = 458, WHOLE_MAX = 744, FLAG_H = 16, ABOVE = FLAG_H + 1, BELOW = 8 };          /* of a whole song: the letters' row; the line for what is left and the minutes */
struct place { int lay, n, x, y, w, h; int16_t tx, ty; uint8_t tf; struct cdjv_rect words, lane, whole, meter; uint8_t thin, small, peaks, over; };          /* n: how many decks; h: a row's, a waveform's in DOUBLE; tx, ty, tf: the time; over: the letters lie on the peaks, there is no row for them; small: SINGLE's small ones; thin: lane_geometry()'s; peaks: rows, or upright columns, of a whole song without hot cues */
struct signs { uint8_t slip, rev, sync, range, q, mt, flac; char loop[12]; };              /* slip: 1 = SLIP is on, 2 = it slips */
struct shown { struct desk_deck d; struct signs g; struct lane_view lane; struct ring_key ring; struct over_cols cols; struct over_view over; struct cls_shown classic; uint8_t how; };
struct priv { uint32_t magic; int set; struct shown s[DESK_MOST]; struct meters_view meter; struct meters_out out; struct desk next; struct cdjv_state foot; };
_Static_assert(sizeof(struct priv) <= sizeof ((struct cdjv_canvas *)0)->priv, "priv fits");

#define LOW_LANE 40                      /* a waveform's row, lower than this: nothing above it */
#define R(x, y, w, h) (struct cdjv_rect){ (int16_t)(x), (int16_t)(y), (int16_t)(w), (int16_t)(h) }
static void changed(struct cdjv_canvas *c, struct cdjv_rect r) { cdjv_changed(c, r); }

static void letters_room(struct place *p)                        /* for the cues' letters on the whole song: from the edges beside the large waveform and from gaps, never from its height */
{
    if (!p->whole.w) return;
    p->peaks = (uint8_t)(p->lay == CDJV_VERTICAL ? p->whole.w : p->whole.h - BELOW);
    if (p->over) { p->thin = 2; return; }
    if (p->lay == CDJV_VERTICAL) p->whole.w += 3;
    else if (p->lay == CDJV_DOUBLE) { p->y -= 5; p->ty -= 5; p->words.y -= 5; p->words.h += 5; p->meter.y -= 5; p->whole.y -= 5; p->whole.h += 10; }
    else { const int one = p->lay == CDJV_SINGLE; p->lane.h -= 6; p->thin = 2; p->meter.y -= 6 * one; p->whole.y -= 8 - one; p->whole.h += 8 - one; }
}
static int column_w(int n) { return (798 - 6 * (n - 1)) / n; }              /* 262 with three; 6 between them */
static struct place place_of(int lay, int i, int n, int big, int meter, int classic)         /* meter: there is one, and what is beside it is a little shorter */
{
    struct place p = { .lay = lay, .n = n }; const int w = column_w(n), x = 1 + i * (w + 6);
    if (lay == CDJV_VERTICAL) {
        p.x = x; p.w = w; p.words = R(x, 0, w, 432); p.whole = R(x, 66, 74, meter ? 265 : 280); p.lane = R(x + 78, 46, w - 78, meter ? 285 : 300); p.meter = R(x, 332, w, 16); p.tx = (int16_t)(x + (n > 3 ? 1 : 2)); p.ty = 351; p.tf = n > 3 ? T_M : T_KEY;
    } else if (lay == CDJV_STACKED) {
        const int H = 435 / n, y = i * H, low = n > 3 ? 30 : 32, song = meter ? 544 : 644;
        p.y = y; p.w = 800; p.h = H - 3; p.words = R(0, y, 800, H - 2); p.lane = R(52, y + (n > 3 ? 23 : 27), 748, H - low - (n > 3 ? 26 : 33)); p.whole = R(52, y + H - 3 - low, song, low); p.over = n > 3;
        p.meter = R(600, y + H - (n > 3 ? 31 : 43), 200, n > 3 ? 26 : 22); p.tx = 471; p.ty = (int16_t)(y + (n > 3 ? 3 : 4)); p.tf = T_M;
    } else if (lay == CDJV_DOUBLE) {
        const int H = 228 / n;
        p.x = x; p.y = 232; p.w = w; p.h = H - 2; p.words = R(x, 232, w, 200); p.lane = R(44, i * H, 756, H - 2); p.thin = 1; p.whole = R(x, 364, w, 30); p.meter = R(x, 353, w, n > 3 ? 15 : 11); p.tx = (int16_t)(x + 2); p.ty = n > 3 ? 294 : 288; p.tf = n > 3 ? T_KEY : T_BIG;
        if (n > 3) { p.whole.y += 4; p.whole.h -= 4; }
    } else if (lay == CDJV_DJ) {             /* under VJ View's picture: as SINGLE's small ones, a little lower */
        const int y = CDJV_DJ_TOP(n) + i * 74;
        p.y = y; p.w = 800; p.h = 73; p.small = 1; p.words = R(0, y, 800, 73); p.lane = R(44, y + 23, 756, 50); p.thin = 1;
        p.whole = p.meter = R(0, 0, 0, 0); p.tx = 471; p.ty = (int16_t)(y + 2); p.tf = T_M;
    } else if (i == big) {
        p.w = 800; p.words = R(0, 0, 800, 264); p.lane = R(4, 46, 792, meter ? 116 : 128); p.whole = R(4, 178, 744, 34); p.meter = R(4, 162, 792, 15); p.tx = 24; p.ty = 224; p.tf = T_BIG;
    } else {
        const int row = i > big ? i - 1 : i, H = 166 / (n > 2 ? n - 1 : 1), y = 268 + row * H;
        p.y = y; p.w = 800; p.h = H - 2; p.small = 1; p.words = R(0, y, 800, H - 2); p.lane = R(44, y + 23, 756, H - 25); p.thin = 1;
        p.whole = p.meter = R(0, 0, 0, 0); p.tx = 471; p.ty = (int16_t)(y + 2); p.tf = T_M;
    }
    if (!meter) p.meter.w = 0;
    if (!classic) letters_room(&p);
    return p;
}

/* ------------------------------ the words ------------------------------ */
static void right(struct cv *v, int x, int y, const char *t, int f, uint16_t c) { cv_text(v, x - cv_text_w(t, f), y, t, f, c); }
static void artist(struct cv *v, int x, int y, int w, const struct desk_deck *d)
{
    char s[56];
    if (d->lies) { cv_text(v, x, y + 2, FACE_TAKE, T_CHIP, T_WARN); return; }          /* what the DJ has to know now goes before who made it */
    if (w > 30 && cv_fit(s, sizeof s, d->artist, 200, T_S, w) >= 0) cv_text(v, x, y, s, T_S, T_DIM);
}
static void take_two(struct cv *v, int x, int y, const struct desk_deck *d) { (void)d; cv_text(v, x, y, FACE_TAKE_1, T_CHIP, T_WARN); cv_text(v, x, y + 11, FACE_TAKE_2, T_CHIP, T_WARN); }          /* with four decks: in the place of Q and MT, for what sounds has to be known first */
static uint16_t key_ink(const struct desk_deck *d) { return d->fits ? T_OK : T_TEXT; }
static void signs_of(struct signs *g, const struct cdjv_deck *k)
{
    memset(g, 0, sizeof *g);
    if (!k->loaded) return;
    g->slip = k->have & CDJV_SLIP && k->slipping ? 2 : k->slip_armed != 0; g->rev = k->reverse != 0; g->sync = k->have & CDJV_SYNC && k->sync;
    g->flac = (uint8_t)((k->have & CDJV_FLAC) && k->file_type == RRP_FILE_FLAC);
    g->range = k->have & CDJV_RANGE ? k->range : 0; g->q = k->have & CDJV_QUANTIZE && k->quantize; g->mt = k->master_tempo && (k->third || k->have & CDJV_MTEMPO);
    if (k->have & CDJV_LOOP && k->loop_active) loop_text(g->loop, sizeof g->loop, k->have & CDJV_LOOP_BEATS ? k->loop_beats_x32 : 0);
}
static int sign(struct cv *v, int right, int y, const char *t, uint16_t c, int filled) { right -= cv_chip(v, 0, 0, 0, t, 0, 0); if (v) cv_chip(v, right, y, 17, t, c, filled); return right - 5; }
static int bar_signs(struct cv *v, int right, int y, const struct signs *g, int sync, int take, int brief)          /* -> where the title has to end. take: 1 = VINYL gets it, 2 = and the fader in the hand says nothing of it */
{
    if (take) right = sign(v, right, y, brief ? FACE_TAKE_2 : FACE_TAKE, take == 2 ? T_WARN : T_TEXT, take == 2);
    if (g->loop[0]) right = sign(v, right, y, g->loop, T_LOOP, 1);
    if (g->slip) right = sign(v, right, y, "SLIP", T_SLIP, g->slip == 2);
    if (g->rev) right = sign(v, right, y, "REV", T_WARN, 1);
    if (sync) right = sign(v, right, y, sync > 1 ? "MASTER" : "SYNC", sync > 1 ? T_MASTER : T_TEXT, 1);
    return right;
}
static void title(struct cv *v, int x, int y, int w, int h, const struct desk_deck *d, const struct signs *g, int line)
{
    int sync = !line ? 0 : d->master ? 2 : g->sync, r = x + w, take = line == 1 && d->lies ? 2 : 0, end = bar_signs(NULL, r - 2, y, g, sync, take, 0), brief = take && end - x < 70; if (brief) end = bar_signs(NULL, r - 2, y, g, sync, take, 1);          /* SYNC has the place of the BPM's word, if there is one and MASTER does not have it */
    if (end == r - 2 && !g->flac) { face_title(v, x, y, w, h, d); return; }
    const int short_form = g->flac && end - x < 50;
    if (short_form) {                                                 /* a narrow title gets [F] only, never a full chip over another deck */
        struct desk_deck text = *d; text.flac = 0;
        const int end = r - 2 - cdjv_file_chip_w(1, 1) - 5;
        face_title(v, x, y, end - x, h, &text);
        cv_chip(v, end + 5, y + (h - 17) / 2, 17, "[F]", T_TEXT, 0);
        return;
    }
    const int label_x = end + (g->flac ? cdjv_file_chip_w(1, 0) + 5 : 0);
    if (label_x < r) cv_rect(v, label_x, y, r - label_x, h, v->px[y * CDJV_W + x]);  /* the title's own bar continues under the signs */
    face_title(v, x, y, label_x - x, h, d);
    bar_signs(v, r - 2, y + (h - 17) / 2, g, sync, take, brief);
}
static void bpm(struct cv *v, int x, int y, int w, int h, int f, const struct desk_deck *d, const struct signs *g)
{
    face_bpm(v, x, y, w, h, f, d);
    if (g->sync && !d->master) { cv_rect(v, x + 1, y + h - 14, w - 2, 13, T_TEXT); cv_text_mid(v, x, y + h - 14, w, 14, "SYNC", T_CHIP, T_INK); }
}
static void range(struct cv *v, int x, int y, const struct signs *g)      /* as the two-deck view has it: a plus-or-minus and the number */
{
    char n[8] = "WIDE"; int w, pm = g->range != 100;
    if (!g->range) return;
    if (pm) put_num(n, g->range, 1);
    w = cv_text_w(n, T_CHIP) + (pm ? 17 : 6); cv_rect(v, x, y, w, 16, T_PANEL); cv_text(v, x + w - 3 - cv_text_w(n, T_CHIP), y + 3, n, T_CHIP, T_TEXT);
    if (pm) { cv_rect(v, x + 3, y + 6, 8, 2, T_TEXT); cv_rect(v, x + 6, y + 3, 2, 8, T_TEXT); cv_rect(v, x + 3, y + 12, 8, 2, T_TEXT); }
}
static void q_mt(struct cv *v, int x, int y, int dx, int dy, const struct signs *g)          /* each has its place, whether the other is there or not */
{
    if (g->q) cv_chip(v, x, y, 16, "Q", T_MEM, 0);
    if (g->mt) cv_chip(v, x + dx, y + dy, 16, "MT", T_MEM, 0);
}
static void line(struct cv *v, const struct desk_deck *d, const struct signs *g, int x, int y, int h, int bar)          /* STACKED's, and SINGLE's small ones: all in one line. bar: the title's; a short one has no room for TAKE IT */
{
    title(v, x, y, bar, h, d, g, bar < 282 ? 2 : 1); face_cue(v, x + 287, y + (h - 14) / 2, d);
    face_state(v, x + 415, y + (h - 18) / 2, 18, d);
    face_play(v, 562, y + (h - 14) / 2, d->play);          /* two digits before the point keep clear of it */
    right(v, 657, y + (h - 14) / 2, d->pitch, T_S, T_DIM);
    face_bpm(v, 664, y, 70, h, T_M, d);          /* a key as wide as Gbm keeps clear of it */
    right(v, 793, y + (h - 17) / 2, d->key, T_M, key_ink(d));
}
static void words(struct cv *v, const struct place *p, const struct desk_deck *d, const struct signs *g)
{
    int x = p->x, y = p->y, w = p->w, r = x + w, four = p->n > 3;
    if (p->lay == CDJV_VERTICAL) {
        cv_rect(v, x, 0, w, 46, T_BG); cv_rect(v, x, 46, 74, 20, T_BG); cv_rect(v, x, 349, w, 83, T_BG);
        face_tab(v, x, 0, 34, 42, d); title(v, x + 36, 0, w - 36, 22, d, g, 0); if (four && d->lies) take_two(v, x + 1, 43, d); else q_mt(v, x, 47, 23, 0, g);
        if (four) range(v, x + 40, 26, g); else artist(v, x + 40, 27, face_state(v, r, 25, 17, d) - x - 48, d);
        face_state(v, r, 25, 17, d); face_play(v, x + 1, 381, d->play); const int at = cv_text(v, x + 20, 381, d->pitch, T_S, T_DIM) + 6; if (!four) range(v, at, 380, g);
        right(v, r - (four ? 78 : 82), four ? 357 : 355, d->key, four ? T_S : T_M, key_ink(d));
        bpm(v, r - 74, 350, 74, 44, T_M, d, g); face_small(v, x, 400, w, d);
    } else if (p->lay == CDJV_STACKED) {
        const int h = p->h, sx = four ? 236 : 700, sy = four ? y + 3 : y + h - 16;          /* with four the signs stand behind a shorter title: the meter needs their place */
        cv_rect(v, 0, y, 800, four ? 23 : 27, T_BG); face_tab(v, 0, y, 40, h, d); face_strip(v, 5, y + h / 2 + 21, h - h / 2 - 29, d); line(v, d, g, 52, y, four ? 22 : 24, four ? 180 : 282);
        cv_rect(v, sx, sy, 100, 16, T_BG); if (four && d->lies) cv_text(v, sx - 3, y + 6, FACE_TAKE, T_CHIP, T_WARN); else { range(v, sx, sy, g); q_mt(v, sx + 46, sy, 23, 0, g); }
        face_level(v, 43, y, 5, h, d);
    } else if (p->lay == CDJV_DOUBLE) {
        cv_rect(v, x, y, w, 121, T_BG); cv_rect(v, x, 399, w, 33, T_BG);
        face_tab(v, x, y, 34, 26, d); title(v, x + 34, y, w - 34, 26, d, g, 0);
        if (!four) artist(v, x + 4, y + 33, face_state(v, r, y + 31, 18, d) - x - 12, d);
        face_state(v, r, y + 31, 18, d);
        bpm(v, r - 82, y + 54, 82, 44, T_M, d, g);
        face_play(v, x + 4, y + 104, d->play); const int at = cv_text(v, x + (four ? 19 : 22), y + 104, d->pitch, T_S, T_DIM) + 3; right(v, r - 2, y + 102, d->key, T_M, key_ink(d));
        range(v, four ? at : x + 110, y + 103, g); if (four && d->lies) take_two(v, x + 4, y + 29, d); else q_mt(v, four ? x + 2 : x + 153, four ? y + 32 : y + 103, four ? 23 : 22, 0, g);          /* the slider's range beside its value: with four decks Q lay over WIDE */
        face_small(v, x, 400, w, d);
    } else if (!p->small) {
        cv_rect(v, 0, 0, 800, 46, T_BG); cv_rect(v, 752, 178, 48, 34, T_BG); cv_rect(v, 0, 212, 800, 52, T_BG);
        face_tab(v, 4, 1, 40, 42, d); title(v, 46, 1, 750, 24, d, g, 0);
        artist(v, 53, 29, 500, d); face_state(v, 796, 27, 17, d);
        face_play(v, 4, 232, d->play);
        cv_text(v, 188, 220, d->key, T_M, key_ink(d)); cv_text(v, 188, 243, d->pitch, T_S, T_DIM);
        range(v, 240, 220, g); q_mt(v, 757, 178, 0, 18, g);
        face_small(v, 286, 222, 384, d); bpm(v, 696, 216, 100, 46, T_KEY, d, g);
    } else { cv_rect(v, 0, y, 800, 23, T_BG); line(v, d, g, 44, y, 21, 282); }
    if (p->lay == CDJV_DOUBLE) face_tab(v, 0, p->lane.y, 40, p->h, d);
    if (p->small) { face_tab(v, 0, y, 39, p->h, d); face_level(v, 39, y, 5, p->h, d); }
    face_time(v, p->tx, p->ty, p->tf, d);
}
static int only_time(const struct desk_deck *a, const struct desk_deck *b)
{
    struct desk_deck t = *a;
    if (!a->tenth != !b->tenth) return 0;
    memcpy(t.time, b->time, sizeof t.time); t.tenth = b->tenth;
    return !memcmp(&t, b, sizeof t);
}

/* ------------------------------ the whole song, lying ------------------------------ */
static void whole(struct cv *v, const struct cdjv_rect *r, int ext, int flag, const struct over_view *o, const struct over_cols *k, int how)          /* ext: its peaks' rows; flag: how high a letter is */
{
    int bot = r->y + r->h - BELOW, top = bot - ext, px = o->pos == 0xffff ? 0 : o->pos;
    cv_rect(v, r->x, r->y, r->w, r->h, T_BG); cv_rect(v, r->x, top, r->w, ext, T_LANE);
    for (int i = v->x0 - r->x; o->wave > 1 && i < r->w && r->x + i < v->x1; i++) over_stack(v, k, i, r->x + i, bot, 0, how, i < px);
    if (!o->len_ms) return;
    cv_rect(v, r->x, bot + 1, px, 2, T_EDGE); cv_rect(v, r->x + px, bot + 1, r->w - px, 2, T_TEXT);
    uint64_t step = 60000; while (o->len_ms / step > 60) step *= 2;         /* 64 bits, and never many: a length that is no length must not keep the picture for ever */
    for (uint64_t ms = step; ms < o->len_ms; ms += step) cv_rect(v, r->x + (int)(ms * (uint32_t)r->w / o->len_ms), bot + 4, 1, 3, T_EDGE);
    if (o->loop_b) cv_behind(v, r->x + o->loop_a, top, o->loop_b - o->loop_a, ext, cv_mix(T_LANE, T_LOOP, 72));
    if (o->slip >= 0) { cv_rect(v, r->x + o->slip - 2, top, 6, ext, T_BG); for (int y = 0; y < ext; y += 9) cv_rect(v, r->x + o->slip - 1, top + y, 3, ext - y < 6 ? ext - y : 6, T_SLIP); }
    over_lines(v, r->x, top, bot, o);
    cv_rect(v, r->x + px - 1, top, 4, ext, T_BG); over_loop(v, r, top, ext, o); cv_rect(v, r->x + px, top, 2, ext + 3, T_HEAD);
    over_marks(v, r->x, r->w, top, bot, BELOW, o, r->y, flag);
}

/* ------------------------------ a deck ------------------------------ */
/* The deck one is on has a line around all of it: in the gaps beside it, as far as there are any. It is drawn last, for a waveform reaches the edge */
static struct cdjv_rect grown(const struct cdjv_rect *r, int top)          /* top: over it is VJ View's picture */
{
    int x0 = r->x > 2 ? r->x - 2 : 0, y0 = r->y > top ? r->y - 1 : top, x1 = r->x + r->w + 2, y1 = r->y + r->h + 1;
    if (x1 > CDJV_W) x1 = CDJV_W;
    if (y1 > NEXT_Y) y1 = NEXT_Y;
    return R(x0, y0, x1 - x0, y1 - y0);
}
static struct cdjv_rect strip_of(const struct place *p) { struct cdjv_rect r = R(0, p->lane.y, CDJV_W, p->lane.h); return grown(&r, 0); }          /* DOUBLE: a deck's waveform with its number, which is not beside its words */
static struct cdjv_rect frame_of(const struct place *p) { return grown(&p->words, p->lay == CDJV_DJ ? CDJV_DJ_TOP(p->n) : 0); }
static void around(struct cdjv_canvas *c, const struct place *p, uint16_t colour)
{
    struct cv v = { c->px, 0, 0, CDJV_W, NEXT_Y, 0 }; const struct cdjv_rect w = frame_of(p), s = strip_of(p);
    face_outline(&v, w.x, w.y, w.w, w.h, colour); if (p->lay == CDJV_DOUBLE) face_outline(&v, s.x, s.y, s.w, s.h, colour);
    c->px_drawn += v.n;
}
static uint16_t *deck_draw(struct cdjv_canvas *c, struct shown *o, uint16_t *ring, const struct cdjv_state *s, const struct cdjv_deck *k, const struct cdjv_deck *lead, const struct desk_deck *d, const struct place *p, const struct meters_view *m, const struct meters_view *was, int full)
{
    static struct cdjv_state one;        /* the painters take the song from a state */
    int up = p->lay == CDJV_VERTICAL, redo = 0, n = d->n - 1, how = d->level > 0 && d->play == 2 ? WAVE_HEARD : d->play == 2 ? WAVE_CUED : WAVE_STANDS;
    struct cv v = { c->px, 0, 0, CDJV_W, NEXT_Y, 0 }; struct lane_geom g; struct lane_view lv; struct over_view ov; struct cdjv_rect cols; struct signs sg;

    signs_of(&sg, k); if (!full && o->d.chosen != d->chosen) { full = 1; around(c, p, T_BG); changed(c, frame_of(p)); if (p->lay == CDJV_DOUBLE) changed(c, strip_of(p)); }          /* the line comes or goes: all of this deck anew */
    if (full || !only_time(&o->d, d) || memcmp(&sg, &o->g, sizeof sg)) { words(&v, p, d, &sg); if (!full) { changed(c, p->words); if (p->lay == CDJV_DOUBLE) changed(c, R(0, p->lane.y, 40, p->lane.h)); } }          /* its number is there, too */
    else if (memcmp(&o->d, d, sizeof *d)) {
        struct cdjv_rect r = R(p->tx, p->ty - 1, face_time(NULL, 0, 0, p->tf, d) + 2, cv_text_h(p->tf) + 2);          /* round digits reach a row higher */
        cv_rect(&v, r.x, r.y, r.w, r.h, T_BG); face_time(&v, p->tx, p->ty, p->tf, d); if (!full) changed(c, r);
    }
    o->g = sg; one = *s; one.layout = (uint8_t)p->lay; one.deck[n & 1] = *k;
    if (p->meter.w && meters_draw(&v, &p->meter, m, full ? NULL : was) && !full) changed(c, p->meter);
    if (CLASSIC(&one)) {
        if (lead && lead != k) one.deck[~n & 1] = *lead; else memset(&one.deck[~n & 1], 0, sizeof *k);
        cls_deck(&one, n & 1, n, m->out[n] ? CLS_OUT : m->hand == n ? CLS_HAND : CLS_OTHER, &p->lane, &p->whole, up, c, &v, &o->classic, &o->cols, full); o->d = *d; c->px_drawn += v.n; return ring;
    }
    /* four decks, SINGLE: a row is too low for the count to the next cue above the waveform. So that line lies outside of what may be drawn, and the waveform has all of the row */
    struct cdjv_rect lane = p->lane; const int low = !up && lane.h < LOW_LANE; if (low) { lane.y -= LANE_RAIL; lane.h += LANE_RAIL; }
    if (up) upright_geometry(&g, &lane, s->playhead_q8, 1, 0); else lane_geometry(&g, &lane, s->playhead_q8, p->thin);
    g.how = how; g.thin = 0;             /* thin: only the smaller edge above and below; whose it is the number beside it says */
    wave_peaks(k, &c->peaks[n]); lane_resolve(&one, n & 1, &g, &lv);
    if (lv.msg != 1 && lv.msg != 2) redo = lane_ring(&one, n & 1, &g, lv.first, &c->peaks[n], &o->ring, ring, &c->px_new);
    if (full || redo || o->how != how || memcmp(&lv, &o->lane, sizeof lv)) {
        v.x0 = p->lane.x; v.y0 = p->lane.y; v.x1 = v.x0 + p->lane.w; v.y1 = v.y0 + p->lane.h;
        if (up) upright_lane(&v, &g, &lv, ring); else lane_draw(&v, &g, &lv, ring);
        if (low && !lane_bare(lv.msg)) for (int i = lv.nmarks; i-- > 0;) if (lv.mark[i].kind == CDJV_CUE_HOT && lv.mark[i].lab != NO_LETTER) {          /* the letters small, on it */
            const char t[2] = { (char)lv.mark[i].ch, 0 }; const int x = lane.x + lv.mark[i].lab;
            cv_rect(&v, x, p->lane.y, 13, 13, lv.mark[i].c); cv_text_mid(&v, x, p->lane.y, 13, 13, t, T_CHIP, T_INK);
        }
        if (!full) changed(c, p->lane);
    }
    if (p->whole.w) {
        struct cdjv_rect all = p->whole, r = all; int ext = over_hot(s, k) && !p->over ? all.h - ABOVE - BELOW : p->peaks;
        if (up && !over_hot(s, k)) all.w = p->peaks;
        cols = up ? upright_cols(&all) : R(0, 0, all.w, ext + OVER_FRAME);
        over_resolve(&one, n & 1, &cols, &c->peaks[n], &o->cols, &ov);
        if (full || o->how != how || memcmp(&ov, &o->over, sizeof ov)) {
            if (!full && o->how == how) over_moved(&o->over, &ov, cols.w, up, &r);          /* most pictures: only the playhead */
            v.x0 = r.x; v.y0 = r.y; v.x1 = v.x0 + r.w; v.y1 = v.y0 + r.h;
            if (up) { cv_rect(&v, all.x + all.w, r.y, p->whole.w - all.w, r.h, T_BG); upright_over(&v, &all, &ov, &o->cols, -1, how); } else whole(&v, &all, ext, p->over ? 12 : FLAG_H, &ov, &o->cols, how);
            if (!full) changed(c, r);
        }
        o->over = ov;
    }
    o->d = *d; o->lane = lv; o->how = (uint8_t)how; c->px_drawn += v.n;
    return ring + g.w * g.ext;
}
/* What the line under the decks and the row of boxes are made of. Without the wheel's word or the right side's deck the old line stood until something else changed */
static int same_line(const struct desk *a, const struct desk *b)
{
    for (int i = 0; i < DESK_MOST; i++) if (a->d[i].play != b->d[i].play || a->d[i].mine != b->d[i].mine || a->d[i].one != b->d[i].one) return 0;
    return a->decks == b->decks && a->care == b->care && a->left == b->left && a->act == b->act && a->right == b->right && a->jog == b->jog && !strcmp(a->next, b->next) && a->side == b->side && !memcmp(&a->back[4], &b->back[4], sizeof a->back[4]) && !memcmp(&a->back_2[4], &b->back_2[4], sizeof a->back_2[4]) && !memcmp(&a->set, &b->set, sizeof a->set);
}
int three_draw(const struct cdjv_state *s, const struct cdjv_deck *song, const struct desk *k, int big, struct cdjv_canvas *c)
{
    const int n = desk_decks(k), w = column_w(n) + 6, classic = s->extra & CDJV_X_CLASSIC, meter = s->extra & CDJV_X_METER && !classic;
    struct priv *p = (struct priv *)(void *)c->priv; int set = 1 + s->layout * 4 + (s->layout == CDJV_SINGLE ? big : 0) + xrr_deck_set * 64 + (s->extra & (CDJV_X_CLASSIC | CDJV_X_METER)) * 256 + n * 65536 + (s->cue_marks << 20), full = p->magic != MAGIC || p->set != set;
    struct cv all = { c->px, 0, 0, CDJV_W, CDJV_H, 0 }; uint16_t *ring = c->ring; const struct cdjv_rect foot = R(0, FOOT_Y, CDJV_W, CDJV_H - FOOT_Y), next = R(0, NEXT_Y, CDJV_W, FOOT_Y - NEXT_Y); struct cdjv_state f;
    c->nrects = 0; c->px_new = c->px_drawn = 0;
    if (full) {
        const struct meters_out out = p->magic == MAGIC ? p->out : (struct meters_out){ 0 };          /* another layout: who is out of time is known */
        memset(p, 0, sizeof *p); p->magic = MAGIC; p->set = set; p->out = out;
        cv_rect(&all, 0, 0, CDJV_W, CDJV_H, T_BG); changed(c, R(0, 0, CDJV_W, CDJV_H));
        if (s->layout == CDJV_VERTICAL || s->layout == CDJV_DOUBLE) for (int i = 1; i < n; i++) cv_rect(&all, i * w - 3, s->layout != CDJV_DOUBLE ? 0 : classic ? 232 : 227, 1, s->layout != CDJV_DOUBLE ? 432 : classic ? 200 : 205, F_LINE);
    }
    const struct cdjv_deck *of[DESK_MOST] = { &s->deck[0], &s->deck[1], song, n > 3 ? song + 1 : NULL }, *lead = NULL; struct meters_view m = { 0 }; int hand = -1;
    for (int i = 2 * n - 1; i >= 0; i--) { const struct cdjv_deck *q = of[i % n]; if (q->loaded && q->have & CDJV_PLAY && q->playing && (i >= n || (q->have & CDJV_MASTER && q->master))) lead = q; }
    for (int i = 0; i < n; i++) if (k->d[i].chosen || (hand < 0 && k->d[i].hand)) hand = i;
    if (s->extra & CDJV_X_METER) { const struct place at = place_of(s->layout, big, n, big, 1, 0); meters_resolve(of, n, hand, s->extra & CDJV_X_STEP, at.meter.w, s->ms, &p->out, &m); }
    for (int i = 0; i < n; i++) {
        const struct place at = place_of(s->layout, i, n, big, meter, classic); struct desk_deck d = k->d[i]; if (n > 3 && (at.lay == CDJV_DOUBLE || at.lay == CDJV_VERTICAL)) d.tenth = 0;          /* no room for tenths */
        d.flac = (uint8_t)cdjv_file_on(s, of[i]);               /* one state gate for every deck, including the extra ones */
        ring = deck_draw(c, &p->s[i], ring, s, of[i], lead, &d, &at, &m, &p->meter, full);
    }
    for (int i = 0; i < n; i++) if (k->d[i].chosen) { const struct place at = place_of(s->layout, i, n, big, meter, classic); around(c, &at, F_LIGHT); }          /* once more, last: a neighbour that lost its line may have taken a row of this one */
    p->meter = m;
    const struct cdjv_rect low = R(0, NEXT_Y, CDJV_W, CDJV_H - NEXT_Y); const int anew = full || p->next.row != k->row;          /* the row of boxes is as high as both lines */
    if (anew || !same_line(&p->next, k)) {
        struct cv line = { c->px, 0, NEXT_Y, CDJV_W, FOOT_Y, 0 };          /* large letters hang below it: what is under it is its own, too, but not the last line */
        if (k->row) face_row(&all, low.x, low.y, low.w, low.h, k); else { if (anew) cv_rect(&all, low.x, low.y, low.w, low.h, T_BG); else cv_rect(&line, 0, NEXT_Y + NEXT_H, CDJV_W, FOOT_Y - NEXT_Y - NEXT_H, T_BG); face_next(&line, 0, NEXT_Y, CDJV_W, NEXT_H, k); all.n += line.n; }
        if (!full) changed(c, k->row || anew ? low : next);
        p->next = *k;
    }
    memset(&f, 0, sizeof f);             /* what the last line shows */
    f.have = s->have; f.fx_on = s->fx_on; memcpy(f.fx_name, s->fx_name, sizeof f.fx_name); memcpy(f.fx_ch, s->fx_ch, sizeof f.fx_ch); memcpy(f.fx_value, s->fx_value, sizeof f.fx_value);
    memcpy(f.cfx_name, s->cfx_name, sizeof f.cfx_name); f.foot_lent = s->foot_lent; f.autoplay = s->autoplay;
    f.quick = s->quick; memcpy(f.readout, s->readout, sizeof f.readout); f.set_s = s->set_s; f.set_len_s = s->set_len_s; f.rec_s = s->rec_s;
    if (!k->row && (anew || memcmp(&f, &p->foot, sizeof f))) { cdjv_fx_line(s, c, &foot); if (!anew) changed(c, foot); p->foot = f; }
    c->px_drawn += all.n;
    return (int)c->nrects;
}
