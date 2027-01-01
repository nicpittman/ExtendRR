/* gro_draw.c -- ExtendRR: the groovebox: its panel and its line. See gro_mod.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Draws a struct gro_face and asks nobody anything. The panel has the form of the FX page (../../ui/dock.h): its name, who hears it and which
 * deck it follows; the pads as they are on the unit, deck 1's on the left and deck 2's on the right; the song's key, tempo, part and beat; the
 * fields; the last line, which says what TURN does and where PUSH goes. The marked field has its value between arrows, and a small arrow points to the
 * next one. What is on is green, what the knob changes white; it is red once the room can hear it.
 */
#include <stdio.h>
#include <string.h>
#include "../../ui/dock.h"
#include "../phrases/phrases.h"
#include "gro_mod.h"
#include "../../ask/view.h"

enum { FLDS = 52, PADS = 44, ROW = GRO_F_OUT + 1 };
static const uint8_t FLD_W[ROW] = { 79, 78, 82, 78, 74, 88, 84, 77, 80 };        /* nine fields, each as wide as its longest value wants it between the arrows (COMMON, SHUFFLE, 12A C#m), 7 between them: 776 */
/* where each row stands, by the panel's height: under both decks, or over the waveforms of one (gro_show.c). The rows are the same, only closer */
static const struct rows { int h, pads, beat, beat_h, flds, foot; } ROWS[] = {
    { DOCK_H, DOCK_TILE_Y, 78, 24, 107, DOCK_FOOT }, { GRO_OVER1_H, DOCK_TILE_Y, 77, 24, 105, 165 }, { GRO_OVER2_H, 26, 72, 20, 95, 153 } };
static const struct rows *R = ROWS;        /* the groove's thread only */
#define NAVY UI_RGB(32, 58, 134)           /* the title; on air it is red. Green only what is on */
#define AIR  UI_RGB(200, 32, 32)
static const char *const PART[GRO_PARTS] = { "HATS", "CLAP", "PERC", "KICK" };
static int mid(int y, int h, const ui_font *f) { return y + (h - f->cap) / 2; }

static const char *where(const struct gro_face *f)
{
    static const char *const FADER[2][2] = { { "FADER 1 IS CLOSED", "THE ROOM HEARS IT: FADER 1" }, { "FADER 2 IS CLOSED", "THE ROOM HEARS IT: FADER 2" } };
    if (f->dj.room >= GRO_FADER) return FADER[(f->dj.room - GRO_FADER) & 1][f->now.open != 0];
    return f->now.room >= 100 ? "THE ROOM HEARS IT" : f->dj.room ? "FADING INTO THE ROOM" : f->now.room > 0 ? "FADING OUT OF THE ROOM" : f->demo ? "DEMO, ONLY IN THE HEADPHONES" : "ONLY IN THE HEADPHONES";
}
static const char *waits(const struct gro_face *f)                    /* why nothing sounds, NULL = it runs */
{
    return f->room.deck < 0 ? f->dj.beat == GRO_B_DECK1 ? "DECK 1 IS STOPPED: WAITING" : f->dj.beat ? "DECK 2 IS STOPPED: WAITING" : "NO DECK IS PLAYING: WAITING" : !f->room.grid ? "NO BEAT GRID: SILENT" : !f->now.runs ? "WAITING FOR THE SONG" : NULL;
}
static int may(const struct gro_face *f, int p) { return f->now.may >> p & 1; }
static void state(const struct gro_face *f, int p, char *t, unsigned n)
{
    int want = f->dj.parts >> p & 1, live = f->now.live >> p & 1;
    snprintf(t, n, "%s", want == live ? want ? f->now.runs ? "ON" : "WAITS" : "off" : !want ? "ENDS" : f->now.runs && !may(f, p) ? "PAUSED" : "STARTS");
}
/* where the song is: "BREAK: FULL IN 8", or only the bar */
static void part(const struct gro_face *f, char *t, unsigned n)
{
    const struct gro_where *w = &f->room.at; const char *is = phr_name(w->kind), *to = phr_name(w->next); int bar = f->now.bar % 8 + 1;
    if (!f->room.secs) snprintf(t, n, f->room.reads ? "BAR %d, READS THE SONG" : f->dj.follow ? "BAR %d, NO PHRASES" : "BAR %d", bar);
    else if (w->left > 0 && *to) snprintf(t, n, "%s: %s IN %d", *is ? is : "NOW", to, w->left);
    else snprintf(t, n, "%s BAR %d", is, bar);
}
static void tempo(const struct gro_face *f, char *t, unsigned n) { snprintf(t, n, "%d.%02d BPM", f->room.bpm_x100 / 100, f->room.bpm_x100 % 100); }
static void key(const struct gro_face *f, char *t, unsigned n)
{
    char k[16];
    gro_key_text(f->room.key, k, sizeof k);
    if (f->room.key < 0) snprintf(t, n, "NO KEY: CHOOSE ONE"); else snprintf(t, n, "KEY %s%s", k, f->dj.key >= 0 ? " (yours)" : "");
}
static void lamps(const ui_surface *s, const struct gro_face *f, int x, int y, int each, int h)
{
    for (int i = 0; i < 4; i++, x += each) {
        if (f->now.step >= 0 && f->now.step / 4 % 4 == i) ui_fill(s, x, y + 5, each - 8, h - 10, i ? UI_GREY : UI_WHITE); else ui_outline(s, x, y + 5, each - 8, h - 10, 1, UI_DIM);
    }
}
static int air_of(const struct gro_face *f) { return f->dj.room >= GRO_FADER ? f->now.open : f->dj.room || f->now.room; }        /* the room can hear it */
/* a value that TURN changes: between two small arrows, dark where there is no more that way */
static void arrow(const ui_surface *s, int x, int y, int right, uint16_t c) { for (int k = 0; k < 4; k++) ui_fill(s, right ? x + k : x + 3 - k, y + k, 1, 9 - 2 * k, c); }
static void turns(const ui_surface *s, int x, int w, int y, const char *v, int less, int more, uint16_t fg, uint16_t none, uint16_t bg)
{
    const int room = w - 12; const ui_font *font = ui_text_w(&UI_B, v) > room ? &UI_S : &UI_B; int tw = ui_text_w(font, v), at = x + (w - (tw > room ? room : tw)) / 2, mid_y = y + (UI_B.cap - 9) / 2;
    arrow(s, x, mid_y, 0, less ? fg : none); ui_text_fit(s, at, y + (UI_B.cap - font->cap) / 2, room + 2, font, v, fg, bg); arrow(s, x + w - 4, mid_y, 1, more ? fg : none);
}
/* the button that opened it, and what it does while the panel is there (gro_keys.c: held) */
static const char *opener(const struct gro_face *f) { return f->demo ? "end" : f->dj.pads[0] && f->dj.pads[1] ? "hide" : "pads back"; }
/* its name, who hears it, its button, whose beat it has; as the FX page has whose pads they are. The last is a field too. -> what is free before the button's words */
static int head(const ui_surface *s, const struct gro_face *f)
{
    static const char *const OF[GRO_BEATS] = { "MASTER", "DECK 1", "DECK 2" };
    char t[40]; int x = dock_chip(s, DOCK_EDGE, "GROOVEBOX", 1, UI_BLACK, DOCK_LIGHT), right = DOCK_W - DOCK_EDGE;
    x = dock_chip(s, x, where(f), air_of(f), UI_WHITE, AIR) - 4;
    if (f->dj.field == GRO_F_BEAT) {
        ui_block(s, right - 90, 3, 90, 21, UI_SELECT, UI_BLACK); turns(s, right - 88, 86, 8, OF[f->dj.beat], f->dj.beat > 0, f->dj.beat < GRO_BEATS - 1, UI_BLACK, UI_DIM, UI_SELECT);
        right = ui_text_right(s, right - 98, 8, &UI_S, "BEAT OF", UI_WHITE, UI_BLACK);
    } else {
        if (f->room.deck >= 0 || f->dj.beat) snprintf(t, sizeof t, "beat of DECK %d%s", (f->dj.beat ? f->dj.beat - 1 : f->room.deck) + 1, f->dj.beat ? " only" : ""); else snprintf(t, sizeof t, "beat of the MASTER");
        right = ui_text_right(s, right, 8, &UI_S, t, UI_WHITE, UI_BLACK);
    }
    snprintf(t, sizeof t, "HOLD %s: %s", gro_opener(), opener(f)); right -= 2 * UI_PAD;
    int room = right - ui_text_w(&UI_S, t) - x;
    if (room >= UI_PAD) ui_text_right(s, right, 8, &UI_S, t, UI_GREY, UI_BLACK);
    return room;
}
/* the song's key, tempo and part, and the beat */
static void song(const ui_surface *s, const struct gro_face *f)
{
    int y = mid(R->beat, R->beat_h, &UI_B), x = dock_side(1); const char *no = waits(f); char t[40];
    key(f, t, sizeof t); ui_text(s, DOCK_EDGE + 2, y, &UI_B, t, UI_WHITE, UI_BLACK);
    if (no) { ui_text(s, x, y, &UI_B, no, UI_WHITE, UI_BLACK); return; }
    tempo(f, t, sizeof t); ui_text(s, dock_tile(2), y, &UI_B, t, UI_WHITE, UI_BLACK);
    part(f, t, sizeof t); ui_text_fit(s, x, y, 226, &UI_B, t, UI_WHITE, UI_BLACK);
    lamps(s, f, x + 236, R->beat, 39, R->beat_h);
}
static void pads(const ui_surface *s, const struct gro_face *f, int d)           /* the four of one deck */
{
    static const char *const KIND[1 + GRO_SYNTHS] = { "CHORD", "CHORD", "CHORD", "CHORD", "CHORD", "CHORD", "CHORD", "BASS", "LINE" };
    for (int n = 0; n < 4; n++) {
        int x = dock_tile(4 * d + n), y = R->pads, w = DOCK_TILE, ours = f->dj.pads[d], on, soon = 0; char a[16], b[16], no[2] = { (char)('1' + n + 4 * d), 0 };
        if (!d) { snprintf(a, sizeof a, "%s", PART[n]); state(f, n, b, sizeof b); on = f->dj.parts >> n & f->now.live >> n & 1; soon = (f->dj.parts ^ f->now.live) >> n & 1; }
        else {
            int by = f->room.key >= 0 && f->now.runs && f->now.chord == n + 1;
            if (gro_sound(f->dj.synth, f->dj.kit) == GRO_Y_SUB) gro_root_text(f->room.key, f->dj.which, n, a, sizeof a); else gro_chord_text(f->room.key, f->dj.which, n, a, sizeof a);
            snprintf(b, sizeof b, "%s", f->room.key < 0 ? "" : f->comes ? "LOADS" : by ? "PLAYS" : KIND[1 + f->dj.synth]);
            on = by || (f->room.key >= 0 && (f->dj.held | f->dj.held >> 4) >> n & 1);
        }
        if (!f->now.runs) on = 0;                      /* the song stands: it is in, and nothing sounds */
        if (!ours) snprintf(b, sizeof b, "stock");
        if (!d && !strcmp(b, "PAUSED")) soon = 0;
        uint16_t bg = on && ours ? UI_GREEN : ours ? DOCK_REST : UI_BLACK, fg = !ours ? UI_DIM : on ? UI_BLACK : UI_WHITE;
        dock_pad(s, x, y, PADS, bg, soon && ours ? UI_WHITE : 0);
        int at = ui_text(s, x + 8, y + 8, &UI_S, no, on && ours ? UI_BLACK : ours ? UI_GREY : UI_DIM, bg) + 6;
        ui_text_fit(s, at, y + 7, x + w - 5 - at, &UI_B, a, fg, bg);
        ui_text_fit(s, at, y + 26, x + w - 5 - at, &UI_S, b, on && ours ? UI_BLACK : soon && ours ? UI_WHITE : ours ? UI_GREY : UI_DIM, bg);
    }
}
static const char *value(const struct gro_face *f, int i, char *t, unsigned n)
{
    static const char *const FOLLOWS[GRO_FOLLOWS] = { "OFF", "DRUMS", "ALL" };
    switch (i) {
    case GRO_F_VOLUME: snprintf(t, n, "%d %%", f->dj.volume); return t;
    case GRO_F_ENERGY: if (f->now.runs && f->now.most < f->dj.energy) snprintf(t, n, "%d, now %d", f->dj.energy & 7, f->now.most & 7); else snprintf(t, n, "%d of 4", f->dj.energy); return t;
    case GRO_F_RHYTHM: return gro_rhythm_name(f->dj.rhythm);
    case GRO_F_KIT:    return gro_kit_name(f->dj.kit);
    case GRO_F_SYNTH:  return gro_synth_name(f->dj.synth);
    case GRO_F_CHORDS: return gro_cset_name(f->dj.which);
    case GRO_F_KEY:    gro_key_text(f->dj.key, t, n); return f->dj.key < 0 ? "AUTO" : t;
    case GRO_F_SONG:   return FOLLOWS[f->dj.follow];
    default:           break;
    }
    if (f->dj.pick != GRO_FADER) return f->dj.pick == GRO_STOP ? "STOP" : f->dj.pick ? "ROOM" : "PHONES";
    int d = f->dj.room >= GRO_FADER ? f->dj.room - GRO_FADER : f->room.free;
    if (d < 0) return "FADER";
    snprintf(t, n, "FADER %d", (d & 1) + 1); return t;
}
static const char *const NAME[GRO_FIELDS] = { "VOLUME", "ENERGY", "RHYTHM", "KIT", "SYNTH", "CHORDS", "KEY", "FOLLOW", "OUT", "BEAT" };
static int asks(const struct gro_face *f) { return f->dj.pick != (f->dj.room > GRO_FADER ? GRO_FADER : f->dj.room); }      /* OUT: something is chosen, and not yet pushed */
/* is there one more in that direction */
static int more(const struct gro_face *f, int i, int up)
{
    const struct gro_dj *d = &f->dj; const int is[] = { d->volume, d->energy, d->rhythm, d->kit, d->synth, (int)(d->which & 15), d->key, d->follow, d->pick }, least[] = { 0, 1, 0, 0, GRO_AUTO, 0, -1, 0, GRO_STOP }, most[] = { 100, 4, GRO_RHYTHMS - 1, GRO_KITS - 1, GRO_SYNTHS - 1, GRO_CSETS - 1, GRO_KEYS - 1, GRO_FOLLOWS - 1, GRO_FADER };
    return (i == GRO_F_CHORDS && d->which >> 4) || (up ? is[i] < most[i] : is[i] > least[i]);      /* YOURS: back to a set, either way */
}
static void fields(const ui_surface *s, const struct gro_face *f)
{
    char t[24];
    for (int i = 0, x = DOCK_EDGE; i < ROW; x += FLD_W[i++] + 7) {
        int y = R->flds, w = FLD_W[i], sel = f->dj.field == i, ask = i == GRO_F_OUT && asks(f), air = ask && f->dj.pick == 1;
        int idle = i == GRO_F_SONG && !f->room.secs && f->now.runs;                /* it is set, and there is nothing to follow */
        uint16_t bg = air ? AIR : ask || sel ? UI_SELECT : UI_BLACK, fg = !air && (ask || sel) ? UI_BLACK : idle ? UI_DIM : UI_WHITE;
        if (bg == UI_BLACK) ui_ring(s, x, y, w, FLDS, DOCK_SLATE, UI_BLACK); else ui_block(s, x, y, w, FLDS, bg, UI_BLACK);
        ui_text_fit(s, x + 8, y + 9, w - 12, ask ? &UI_B : &UI_S, ask ? "PUSH FOR" : NAME[i], air ? UI_WHITE : ask || sel ? UI_BLACK : UI_GREY, bg);
        const char *v = value(f, i, t, sizeof t);
        if (i == GRO_F_SYNTH && f->comes) v = "LOADING";
        if (sel) turns(s, x + 2, w - 4, y + 29, v, more(f, i, 0), more(f, i, 1), fg, air ? UI_GREY : UI_DIM, bg);
        else ui_text_fit(s, x + 8, y + 29, w - 10, ui_text_w(&UI_B, v) > w - 10 ? &UI_S : &UI_B, v, fg, bg);
        if (sel && !ask && i < ROW - 1) for (int k = 0; k < 5; k++) ui_fill(s, x + w + 1 + k, y + FLDS / 2 - 5 + k, 1, 11 - 2 * k, UI_SELECT);       /* PUSH goes there */
    }
}
static const char *help(const struct gro_face *f)
{
    static const char *const H[GRO_FIELDS] = {
        "volume, 100 = a full song", "how many hits, 4 = all of them", "the rhythm, from the next bar on",
        "drum sounds and their chord sound", NULL, "other chords. Hold a pad: only that chord", "AUTO = the key of the song, or choose one", NULL, "STOP, PHONES, ROOM or a FADER", "MASTER, or always deck 1 or deck 2" };
    static const char *const SONG[GRO_FOLLOWS] = { "the same in every part of the song", "few hits in a break, then fills", "the same, and chords play automatically" };
    static const char *const SYN[GRO_SYNTHS] = { "wide and short", "a soft electric piano", "an organ", "dark, with a long tail", "slow and wide, while you hold the pad", "short and bright, with an echo", "bass: turn the LOW of the song down first", "HOLD: a sequence with an opening filter" };
    if (f->dj.held & 0xff) return "another chord for this pad";
    if (f->dj.field == GRO_F_SYNTH) return f->comes && f->room.key >= 0 ? "loading. The last sound plays until then" : f->dj.synth < 0 ? "AUTO = the chord sound of the kit" : SYN[f->dj.synth];
    if (f->dj.field == GRO_F_KIT && f->dj.synth >= 0) return "the drums";
    if (f->dj.field != GRO_F_SONG) return H[f->dj.field];
    return f->dj.follow && !f->room.secs && !f->room.reads && f->now.runs ? "no phrases in this song: plays as set" : SONG[f->dj.follow];
}
/* PUSH: which field comes next, or what it does with what is chosen at OUT */
static const char *next(const struct gro_face *f, char *t, unsigned n)
{
    if (f->dj.field == GRO_F_OUT && asks(f)) snprintf(t, n, f->dj.pick == GRO_STOP ? "ends the Groovebox" : f->dj.pick == 1 ? "the room hears it" : f->dj.pick ? "on the fader" : "headphones only");
    else snprintf(t, n, "next, %s", NAME[(f->dj.field + 1) % GRO_FIELDS]);
    return t;
}
/* how to hide it and how to end it, always there. Only BACK where there is no room for both */
static const char *ways(char *t, unsigned n, int room)
{
    snprintf(t, n, "BACK or %s    OUT at STOP: ends it", xrr_panel_hint ? xrr_panel_hint(1) : "TRACK MARK: hide");
    if (ui_text_w(&UI_S, t) > room) snprintf(t, n, "BACK: back    OUT at STOP: ends it");
    return ui_text_w(&UI_S, t) <= room ? t : "BACK: back";
}
/* a key in bold and what it does. -> where the next one begins */
static int does(const ui_surface *s, int x, int y, const char *k, const char *t, int most)
{
    x = ui_text(s, x, y, &UI_B, k, UI_WHITE, UI_BLACK) + 6;
    return ui_text_fit(s, x, y + (UI_B.cap - UI_S.cap), most - x, &UI_S, t, UI_WHITE, UI_BLACK) + 2 * UI_PAD;
}
void gro_draw_panel(uint16_t *px, const struct gro_face *f, int h)
{
    const ui_surface s = { px, DOCK_W, h }; char t[64], u[80]; int right = DOCK_W - DOCK_EDGE;
    for (unsigned i = 0; i < sizeof ROWS / sizeof *ROWS; i++) if (ROWS[i].h == h) R = &ROWS[i];
    int y = R->foot + 5;
    ui_fill(&s, 0, 0, DOCK_W, h, UI_BLACK); ui_fill(&s, 0, 0, DOCK_W, 1, DOCK_SLATE); ui_fill(&s, 0, R->foot - 1, DOCK_W, 1, UI_LINE);
    head(&s, f); pads(&s, f, 0); pads(&s, f, 1); song(&s, f); fields(&s, f);
    if (f->said) { ui_fill(&s, 0, R->foot, DOCK_W, h - R->foot, DOCK_SLATE); ui_text_fit(&s, DOCK_EDGE, y, DOCK_W - 2 * DOCK_EDGE, &UI_B, f->say, UI_WHITE, DOCK_SLATE); return; }
    if (f->demo) { int x = ui_text_right(&s, right, y, &UI_S, "ANY GROOVEBOX BUTTON ENDS THE DEMO", UI_GREY, UI_BLACK); ui_text_fit(&s, DOCK_EDGE, y, x - 2 * UI_PAD - DOCK_EDGE, &UI_S, f->demo, UI_WHITE, UI_BLACK); return; }
    int x = does(&s, DOCK_EDGE, y - 1, "TURN:", help(f), right);
    x = does(&s, x, y - 1, "PUSH:", next(f, t, sizeof t), right);
    ui_text_right(&s, right, y, &UI_S, ways(u, sizeof u, right - x), UI_GREY, UI_BLACK);
}
/* What it says once the panel is away: what plays, who hears it, and the key that brings the panel back */
XRR_MAY_LACK(xrr_cdjview_foot_fx);       /* cdjview_foot.c */
void gro_draw_line(uint16_t *px, const struct gro_face *f)
{
    const ui_surface s = { px, GRO_W, GRO_LH }; char t[96], how[48], on[40] = ""; int y = mid(0, GRO_LH, &UI_S), room = air_of(f), name = ui_text_w(&UI_S, "GROOVEBOX") + 2 * UI_PAD, x;
    uint16_t bg = room ? AIR : NAVY;
    ui_fill(&s, 0, 0, GRO_W, GRO_LH, UI_BLACK); ui_fill(&s, 0, 0, f->said ? GRO_W : name, GRO_LH, bg);
    if (f->said) { ui_text_fit(&s, UI_PAD, mid(0, GRO_LH, &UI_B), GRO_W - 2 * UI_PAD, &UI_B, f->say, UI_WHITE, bg); return; }
    ui_text(&s, UI_PAD, y, &UI_S, "GROOVEBOX", UI_WHITE, bg);
    const char *w = f->dj.leave ? "ENDING" : waits(f);
    for (int p = 0; p < GRO_PARTS; p++) if (f->dj.parts >> p & 1) snprintf(on + strlen(on), sizeof on - strlen(on), "%s%s", *on ? ", " : "", PART[p]);
    snprintf(t, sizeof t, "%s    %s", w ? w : *on ? on : "silent", where(f));
    static const char *const PADS_OF[4] = { "PADS: STOCK", "PADS 1 TO 4: GROOVE", "PADS 5 TO 8: GROOVE", "PADS: GROOVE" };
    snprintf(how, sizeof how, "%s", xrr_panel_hint ? xrr_panel_hint(0) : "TRACK MARK: show");
    x = f->dj.leave ? GRO_W : ui_text_right(&s, GRO_W - UI_PAD, y, &UI_S, how, UI_WHITE, UI_BLACK);
    char fx[20]; if (!f->dj.leave && xrr_cdjview_foot_fx && xrr_cdjview_foot_fx(fx, sizeof fx)) x = ui_text_right(&s, x - 2 * UI_PAD, y, &UI_S, fx, UI_GREEN, UI_BLACK);      /* it hides the view's last line: the effect that runs is said here */
    int end = ui_text_fit(&s, name + UI_PAD, y, x - name - 2 * UI_PAD, &UI_S, t, UI_WHITE, UI_BLACK); const char *p = PADS_OF[!!f->dj.pads[0] + 2 * !!f->dj.pads[1]];
    if (!f->dj.leave && x - 2 * UI_PAD - ui_text_w(&UI_S, p) > end + UI_PAD) ui_text_right(&s, x - 2 * UI_PAD, y, &UI_S, p, UI_GREY, UI_BLACK);
}
