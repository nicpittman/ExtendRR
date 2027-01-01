/* stemdraw.c -- ExtendRR: the STEMS page drawn (see stempage.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * In the form of the sampler and the FX page (../../ui/dock.h): the song of each deck at the top, its four pads as they lie, the moves of the knob, the
 * last line. Green sounds, dark is off, an amber frame waits. Never by colour alone: each tile says it in a word, and how loud it is as a bar in the colour of its
 * deck. Each part has its picture: a microphone, keys, a drum, and all three as layers.
 */
#include <stdio.h>
#include "../../ui/dock.h"
#include "stempage.h"

const char *const STP_PART[SCP_PARTS] = { "VOICE", "MELODY", "DRUMS" };
#define TILE_H 98
#define MOVE_Y (DOCK_TILE_Y + TILE_H + 7)
#define MOVE_H 25
#define MOVE_GAP 4                                        /* the eight moves together are as wide as the tiles, each one as wide as its word */

/* ---- the pictures, 28 x 26 ---- */
#define PIC_W 28
static void stick(const ui_surface *s, int x, int y, int n, int dx, uint16_t c) { for (int i = 0; i < n; i++) ui_fill(s, x + dx * i, y + i / 2, 2, 2, c); }
static void picture(const ui_surface *s, int x, int y, int p, uint16_t c, uint16_t bg)
{
    switch (p) {
    case SCP_VOICE:                                       /* its head, the ring that holds it, the foot */
        ui_block(s, x + 9, y, 10, 15, c, bg);
        for (int i = 0; i < 3; i++) ui_fill(s, x + 9, y + 4 + 3 * i, 5, 1, bg);
        ui_fill(s, x + 5, y + 9, 2, 6, c); ui_fill(s, x + 21, y + 9, 2, 6, c); ui_fill(s, x + 6, y + 15, 2, 2, c); ui_fill(s, x + 20, y + 15, 2, 2, c); ui_fill(s, x + 8, y + 17, 12, 2, c);
        ui_fill(s, x + 13, y + 19, 2, 4, c); ui_fill(s, x + 8, y + 23, 12, 2, c); break;
    case SCP_MELODY:                                      /* keys */
        ui_block(s, x, y + 3, 28, 21, c, bg);
        for (int i = 1; i < 4; i++) { ui_fill(s, x + 7 * i - 1, y + 5, 1, 17, bg); ui_fill(s, x + 7 * i - 3, y + 5, 5, 10, bg); }
        break;
    case SCP_DRUMS:                                       /* two sticks over a drum */
        stick(s, x + 1, y, 13, 1, c); stick(s, x + 25, y, 13, -1, c);
        ui_block(s, x + 2, y + 9, 24, 5, c, bg); ui_fill(s, x + 2, y + 15, 24, 1, c); ui_block(s, x + 2, y + 15, 24, 10, c, bg); ui_fill(s, x + 4, y + 17, 20, 5, bg);
        for (int i = 0; i < 4; i++) ui_fill(s, x + 6 + 5 * i, y + 17, 1, 5, c);
        break;
    default:                                              /* all of them, one over the other */
        for (int i = 0; i < 3; i++) ui_block(s, x + 1, y + 3 + 8 * i, 26, 6, c, bg);
    }
}

static void mid(const ui_surface *s, int x, int y, const ui_font *f, const char *t, uint16_t c, uint16_t bg)
{
    if (f == &UI_M && ui_text_w(f, t) > DOCK_TILE - 4) f = &UI_B;
    if (f == &UI_B && ui_text_w(f, t) > DOCK_TILE - 8) f = &UI_S;
    ui_text(s, x + (DOCK_TILE - ui_text_w(f, t)) / 2, y - f->cap / 2, f, t, c, bg);
}
static void tile(const ui_surface *s, const struct stp_deck *k, int n)
{
    int x = dock_tile(4 * ((k->number - 1) & 1) + n), y = DOCK_TILE_Y, all = n == SCP_PARTS, whole = k->bypass || k->all, off = !all && k->part[n].off, later = off && (k->bypass || !k->heard), level = all ? 0 : k->part[n].level;
    int sounds = all ? whole : !off || later, held = !all && k->held == n + 1; char t[16], no[2] = { (char)('1' + n), 0 };
    uint16_t bg = !k->pads ? UI_BLACK : sounds ? UI_GREEN : DOCK_REST, ink = !k->pads ? sounds ? UI_WHITE : UI_DIM : sounds ? UI_BLACK : all ? UI_WHITE : UI_GREY, low = !k->pads ? UI_DIM : sounds ? UI_BLACK : UI_GREY;
    dock_pad(s, x, y, TILE_H, bg, held ? UI_WHITE : later || (all && k->bypass && !k->all) ? UI_AMBER : 0);
    if (k->pads) ui_text(s, x + 7, y + 8, &UI_S, no, low, bg);
    picture(s, x + (DOCK_TILE - PIC_W) / 2, y + 7, n, ink, bg);
    mid(s, x, y + 46, &UI_M, all ? "ALL ON" : STP_PART[n], ink, bg);
    if (all) snprintf(t, sizeof t, "%s", !whole ? "full song" : k->bypass && !k->all ? "tap: back" : "full song");
    else if (later) snprintf(t, sizeof t, "WAITS"); else if (off) snprintf(t, sizeof t, "OFF");
    else if (level < 100) snprintf(t, sizeof t, "%d %%", level); else snprintf(t, sizeof t, k->only == 1 << n ? "ONLY THIS" : "PLAYS");
    mid(s, x, y + 67, all ? &UI_S : &UI_B, t, !k->pads && sounds ? UI_GREEN : ink, bg);
    if (all) return;
    ui_fill(s, x + 8, y + 81, DOCK_TILE - 16, 9, UI_BLACK); ui_outline(s, x + 8, y + 81, DOCK_TILE - 16, 9, 1, off && !later ? UI_DIM : k->colour);
    if (!off || later) ui_fill(s, x + 10, y + 83, (DOCK_TILE - 20) * level / 100, 5, k->colour);
}
/* no parts to be shown: why, and what to do */
static void none(const ui_surface *s, const struct stp_deck *k)
{
    static const char *const SAYS[][2] = {
        [SCW_NO_SONG] = { "No song loaded", "Load a song that has stems" }, [SCW_LOOKING] = { "Loading the stems", "The full song plays meanwhile" },
        [SCW_NONE] = { "No stems for this song", "OverCue makes them on a computer" }, [SCW_REFUSED] = { "These stems cannot play here", "The full song plays. The log says why" },
        [SCW_GONE] = { "The stick is out", "Its stems went with it. The full song plays" } };
    const char *const *t = SAYS[k->why < SCW_THERE ? k->why : 0]; int x = dock_side((k->number - 1) & 1);
    ui_ring(s, x, DOCK_TILE_Y, DOCK_SIDE, TILE_H, DOCK_SLATE, UI_BLACK);
    ui_text(s, x + (DOCK_SIDE - ui_text_w(&UI_M, t[0])) / 2, DOCK_TILE_Y + 31, &UI_M, t[0], UI_WHITE, UI_BLACK);
    ui_text(s, x + (DOCK_SIDE - ui_text_w(&UI_S, t[1])) / 2, DOCK_TILE_Y + 57, &UI_S, t[1], UI_GREY, UI_BLACK);
}
static void head(const ui_surface *s, const struct stp_deck *k)
{
    const char *t = k->pads ? "PADS = STEMS" : k->other == 3 ? "PADS: DECK 3" : k->other == 4 ? "PADS: DECK 4" : k->why == SCW_THERE ? "BEAT LOOP" : ""; int x = dock_side((k->number - 1) & 1), end = x + DOCK_SIDE, w = t[0] ? ui_text_w(&UI_S, t) + 14 : 0;
    if (k->pads) dock_chip(s, end - w, t, 1, UI_BLACK, DOCK_LIGHT); else if (w) ui_text_right(s, end, 8, &UI_S, t, UI_WHITE, UI_BLACK);
    ui_deck(s, x, 4, 19, k->number - 1);
    ui_text_fit(s, x + UI_DECK_W + 8, 7, DOCK_SIDE - UI_DECK_W - 16 - w, &UI_B, k->song, UI_WHITE, UI_BLACK);
}
static const char *move_word(int i) { return STP_MOVE[i == STP_SWAP || i == STP_FIND ? i : STP_KIND(i)]; }
static int move_at(int i, int *w)                         /* its left edge */
{
    int all = (STP_MOVES - 1) * MOVE_GAP, x = DOCK_EDGE;
    for (int k = 0; k < STP_MOVES; k++) all += ui_text_w(&UI_S, move_word(k));
    const int room = (DOCK_W - 2 * DOCK_EDGE - all) / STP_MOVES;
    for (int k = 0; k < i; k++) x += ui_text_w(&UI_S, move_word(k)) + room + MOVE_GAP;
    *w = ui_text_w(&UI_S, move_word(i)) + room; return x;
}
static void moves(const ui_surface *s, const struct stp_face *f)
{
    static const uint8_t PARTS[STP_SWAP] = { 1 << SCP_MELODY | 1 << SCP_DRUMS, 1 << SCP_VOICE, 1 << SCP_DRUMS };
    for (int i = 0; i < STP_MOVES; i++) {
        int swap = i == STP_SWAP, find = i == STP_FIND, both = swap || find, d = STP_SIDE(i), m = STP_KIND(i), w, x = move_at(i, &w), cur = f->cur == i; const struct stp_deck *k = &f->d[d];
        if (!both && k->why == SCW_THERE && !k->heard) {      /* the parts can be set, and are heard once this is done */
            if (!m) { int last, end = move_at(i + 2, &last) + last; ui_text_fit(s, x + 2, MOVE_Y + (MOVE_H - UI_S.cap) / 2, end - x - 2, &UI_S, k->plays ? "Checking the timing. The full song plays" : "Timing not checked yet. Press PLAY", UI_WHITE, UI_BLACK); }
            continue;
        }
        int can = swap ? f->swap == STP_CAN : find ? f->songs > 0 : k->why == SCW_THERE, on = swap ? f->waits : !find && can && k->only == PARTS[m]; const char *t = move_word(i);
        uint16_t bg = cur ? UI_SELECT : on ? DOCK_LIGHT : DOCK_REST, c = cur || on ? UI_BLACK : can ? UI_WHITE : UI_DIM;
        if (swap && f->waits) { ui_block(s, x, MOVE_Y, w, MOVE_H, UI_AMBER, UI_BLACK); bg = UI_AMBER; c = UI_BLACK; }
        else if (cur || can) ui_block(s, x, MOVE_Y, w, MOVE_H, bg, UI_BLACK); else { ui_ring(s, x, MOVE_Y, w, MOVE_H, DOCK_SLATE, UI_BLACK); bg = UI_BLACK; }
        ui_text(s, x + (w - ui_text_w(&UI_S, t)) / 2, MOVE_Y + (MOVE_H - UI_S.cap) / 2, &UI_S, t, c, bg);
        if (on && !swap) ui_fill(s, x + 10, MOVE_Y + MOVE_H - 4, w - 20, 2, cur ? UI_BLACK : UI_GREEN);      /* it is on now */
    }
}
static void foot(const ui_surface *s, const struct stp_face *f)
{
    char t[96] = "", r[48]; int y = DOCK_FOOT + 5, d, i = f->cur, held = -1;
    if (f->say[0]) { ui_fill(s, 0, DOCK_FOOT, DOCK_W, DOCK_H - DOCK_FOOT, DOCK_SLATE); ui_text_fit(s, DOCK_EDGE, y, DOCK_W - 2 * DOCK_EDGE, &UI_S, f->say, UI_WHITE, DOCK_SLATE); return; }
    for (d = 0; d < 2; d++) if (f->d[d].held) held = d;
    if (f->hide[0]) snprintf(r, sizeof r, "BACK: back   %s", f->hide); else snprintf(r, sizeof r, "BACK: back");
    int x = ui_text_right(s, DOCK_W - DOCK_EDGE, y, &UI_S, r, UI_GREY, UI_BLACK); const struct stp_deck *k = &f->d[STP_SIDE(i)];
    if (held >= 0) { int p = f->d[held].held - 1; snprintf(t, sizeof t, "TURN: how loud %s is, now %d %%", STP_PART[p], f->d[held].part[p].off ? 0 : f->d[held].part[p].level); }
    else if (f->waits) snprintf(t, sizeof t, "SWAP DRUMS comes with the next bar%s", i == STP_SWAP ? "   PUSH: not now" : "");
    else if (i == STP_SWAP) snprintf(t, sizeof t, "PUSH: the drums of the other song, on the next bar");
    else if (i == STP_FIND && f->songs > 0) snprintf(t, sizeof t, "PUSH: the song list with the %d song%s with stems", (int)f->songs, f->songs == 1 ? "" : "s");
    else if (i == STP_FIND) snprintf(t, sizeof t, "%s", f->songs ? "SONGS needs Song list: EXTENDRR" : "No songs with stems on the sticks");
    else if (i >= 0) { static const uint8_t P[] = { 6, 1, 4 }; int m = STP_KIND(i); snprintf(t, sizeof t, "PUSH: deck %d, %s", k->number, k->why == SCW_THERE && k->only == P[m] ? "all parts back" : m == 0 ? "the song without its voice" : m == 1 ? "only the voice" : "only the drums"); }
    else if (f->d[0].pads || f->d[1].pads) snprintf(t, sizeof t, "HOLD a pad + TURN: level   SHIFT + pad: only this part   TURN: moves");
    else if (f->d[0].why == SCW_THERE || f->d[1].why == SCW_THERE) snprintf(t, sizeof t, "BEAT LOOP: the pads switch the parts   TURN: moves");
    ui_text_fit(s, DOCK_EDGE, y, x - DOCK_EDGE - 12, &UI_S, t, UI_WHITE, UI_BLACK);
}
void stp_draw_page(uint16_t *px, const struct stp_face *f)
{
    const ui_surface s = { px, DOCK_W, DOCK_H };
    dock_clear(&s);
    for (int d = 0; d < 2; d++) { head(&s, &f->d[d]); if (f->d[d].why == SCW_THERE) for (int n = 0; n <= SCP_PARTS; n++) tile(&s, &f->d[d], n); else none(&s, &f->d[d]); }
    moves(&s, f); foot(&s, f);
}
/* TRACK MARK took the page away and the pads are stems still: what is off, and the way back */
void stp_draw_line(uint16_t *px, const struct stp_face *f)
{
    const ui_surface s = { px, DOCK_W, STP_LINE_H }; int y = (STP_LINE_H - UI_S.cap) / 2, x;
    ui_fill(&s, 0, 0, DOCK_W, STP_LINE_H, UI_BLACK); x = ui_text(&s, UI_PAD, y, &UI_S, "STEMS", UI_WHITE, UI_BLACK) + 2 * UI_PAD;
    int end = ui_text_right(&s, DOCK_W - UI_PAD, y, &UI_S, f->hide, UI_GREY, UI_BLACK) - UI_PAD;
    for (int d = 0; d < 2; d++) {
        const struct stp_deck *k = &f->d[d]; char t[64]; size_t n;
        if (!k->pads) continue;
        n = (size_t)snprintf(t, sizeof t, "DECK %d PADS:", k->number);
        for (int p = 0; p < SCP_PARTS && !k->bypass; p++) if (k->part[p].off) n += (size_t)snprintf(t + n, sizeof t - n, " %s off", STP_PART[p]);
        if (k->bypass || k->all) snprintf(t + n, sizeof t - n, " full song"); else if (t[n - 1] == ':') snprintf(t + n, sizeof t - n, " levels set");
        if (x + ui_text_w(&UI_S, t) < end) x = ui_text(&s, x, y, &UI_S, t, UI_WHITE, UI_BLACK) + 2 * UI_PAD;
    }
}
