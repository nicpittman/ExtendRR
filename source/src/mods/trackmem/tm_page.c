/* tm_page.c -- ExtendRR: MODS menu > More > Track Memory: the page (see trackmem.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h, all with the knob. PUSH on a word puts it on or takes it off, on Rating and Trim it begins a change (turn,
 * PUSH = keep, BACK = as it was). What is changed holds until power off; PUSH on Save writes it to the stick, and nothing else does.
 * BACK with something not saved asks once.
 */
#include "../../core/xrr.h"
#include "../../platform/decks.h"
#include "../browse/browse.h"
#include "../../ask/page.h"
#include "../../ui/ui.h"
#include "trackmem.h"
#include <stdio.h>
#include <string.h>

#define KEEP_MS 120000                           /* the menu closes after 20 s without a key; here somebody listens for the vocal */
#define SAY_READ "Reading the stick"
enum { R_SONG, R_SAVE, R_STARS, R_TRIM, R_VOCAL, R_OUT, R_WITH, R_WORD, R_OFF = R_WORD + TM_WORDS, ROWS };
static struct {
    int deck, cur, top, ask, later;              /* ask: "save?" is up, later: its second line */
    int edit; struct tm_rec was;                 /* Rating or Trim is being changed */
    int song; struct tm_rec r;                   /* as tm_song; r is that song's */
    char other[2][128];                          /* title and artist on the other deck */
    int st, why, unsaved; long key, alive;
    const char *no;
} P;

static int look(int fresh)                       /* the decks and the stick: 1 = something is other than before */
{
    char t[128], a[128], o[2][128]; int st, why, un = tm_unsaved(), song = tm_song(P.deck, t, a, sizeof t), changed = fresh;
    struct tm_rec now;
    if (tm_song(!P.deck, o[0], o[1], sizeof o[0]) != 1) o[0][0] = o[1][0] = 0;
    st = tm_state(&why);
    if (!P.edit || song != P.song) {
        tm_get(song == 1 ? t : "", song == 1 ? a : "", &now);
        if (song != P.song || memcmp(&now, &P.r, sizeof now)) { P.r = now; P.edit = 0; changed = 1; }
    } else { struct tm_rec b; tm_blank(&b, t, a); if (strcmp(b.title, P.r.title) || strcmp(b.artist, P.r.artist)) { P.edit = 0; tm_get(t, a, &P.r); changed = 1; } }      /* another song came in the middle of it */
    if (song != P.song || strcmp(o[0], P.other[0]) || strcmp(o[1], P.other[1]) || st != P.st || why != P.why || un != P.unsaved) changed = 1;
    P.song = song; memcpy(P.other, o, sizeof o); P.st = st; P.why = why; P.unsaved = un;
    return changed;
}
static void keep(void)                           /* P.r into memory */
{
    int rc = tm_put(&P.r);
    P.no = rc == TM_BUSY_ERR ? "Still saving. Try again" : rc == TM_MANY ? "Full: 2000 songs already have notes" : rc ? "Not enough memory now" : NULL;
    look(1);
}
static int step(int v, int d, int lo, int hi) { v += d; return v < lo ? lo : v > hi ? hi : v; }
static int page_turn(int d, int fast)
{
    P.key = xrr_now_ms();
    if (!tm_on()) return 0;
    if (P.ask) { int l = d > 0; if (l == P.later) return 0; P.later = l; return 1; }
    if (P.edit == R_STARS) { int v = step(P.r.stars, d, 0, 5); if (v == P.r.stars) return 0; P.r.stars = (uint8_t)v; return 1; }
    if (P.edit == R_TRIM) {                      /* none, then -9 .. +9 */
        int least = -TM_TRIM_MOST - 1, is = P.r.trim == TM_NO_TRIM ? least : P.r.trim, v = step(is, d, least, TM_TRIM_MOST);
        if (v == is) return 0;
        if (v == least) v = TM_NO_TRIM;
        P.r.trim = (int8_t)v; return 1;
    }
    int to = step(P.cur, fast ? 5 * d : d, 0, P.song == 1 ? ROWS - 1 : R_SAVE);
    if (to == P.cur) return 0;
    P.cur = to; P.no = NULL;
    return 1;
}
static void here(int *at)                        /* where the deck stands now; again = off */
{
    struct rrp_transport t; uint32_t seen;
    if (*at >= 0) *at = -1;
    else if (rrp_deck_transport(P.deck, &t, &seen) || t.elapsed_ms < 0) { P.no = "The deck has no position now"; return; }
    else *at = t.elapsed_ms / 1000;
    keep();
}
static int page_push(void)
{
    P.key = xrr_now_ms(); P.no = NULL;
    if (!tm_on()) { if (!xrr_cfg_set("track_memory", "on")) xrr_log("TRACKMEM switched on in the menu"); P.cur = P.top = 0; tm_need(); look(1); return 1; }
    if (P.ask) { P.ask = 0; if (P.later) return PAGE_LEAVE; P.cur = R_SAVE; if (tm_begin_save()) P.no = SAY_READ; look(1); return 1; }
    if (P.edit) { P.edit = 0; keep(); return 1; }
    if (P.cur == R_SONG) { P.deck = !P.deck; look(1); return 1; }
    if (P.cur == R_SAVE) { if (!P.unsaved) P.no = "No changes to save"; else if (tm_begin_save()) P.no = SAY_READ; look(1); return 1; }
    if (P.cur == R_OFF) { xrr_cfg_set("track_memory", "off"); xrr_log("TRACKMEM switched off in the menu"); return 1; }
    if (P.song != 1) return 0;
    if (P.st == TMS_SAVES) { P.no = "Still saving. Try again"; return 1; }
    switch (P.cur) {
    case R_STARS: case R_TRIM: P.was = P.r; P.edit = P.cur; if (P.cur == R_TRIM && P.r.trim == TM_NO_TRIM) P.r.trim = 0; return 1;
    case R_VOCAL: here(&P.r.vocal); return 1;
    case R_OUT:   here(&P.r.out); return 1;
    case R_WITH:
        if (P.r.with[0]) P.r.with[0] = 0;
        else if (!P.other[0][0]) { P.no = "Load that song on the other deck first"; return 1; }
        else { char b[260]; snprintf(b, sizeof b, "%s%s%s", P.other[0], P.other[1][0] ? ", " : "", P.other[1]); tm_clean(P.r.with, sizeof P.r.with, b); }
        break;
    default: P.r.words ^= 1u << (P.cur - R_WORD);
    }
    keep();
    return 1;
}
static int page_back(void)
{
    P.key = xrr_now_ms(); P.no = NULL;
    if (P.ask) { P.ask = 0; return 0; }          /* later: it stays in memory */
    if (P.edit) { P.edit = 0; P.r = P.was; return 1; }
    if (!tm_on() || !P.unsaved || P.st == TMS_SAVES || P.st == TMS_NO_STICK) return 0;
    P.ask = 1; P.later = 0;
    return 1;
}
static void page_open(void)
{
    uint32_t st; int k; uint32_t id;
    P.key = xrr_now_ms(); P.no = NULL; P.ask = P.edit = 0;
    if (tm_song(P.deck, P.other[0], P.other[1], sizeof P.other[0]) == 0 && !rrp_deck_rec(!P.deck, &st, &k, &id) && st == 18) P.deck = !P.deck;      /* the deck that has a song */
    P.song = -2; if (tm_on()) tm_need(); look(1);
    if (P.song != 1 || P.cur >= ROWS) P.cur = P.top = 0;
}
static void page_close(void) { P.ask = P.edit = 0; }
static void page_keys(const char *w[3])
{
    static const char *const A[] = { "other deck", "save", "change", "change", "here", "here", "that song" };
    if (!tm_on()) { w[0] = NULL; w[1] = "switch on"; w[2] = "back"; return; }
    w[0] = P.edit ? "change" : "choose";
    w[1] = P.ask ? "choose" : P.edit ? "set" : P.cur == R_OFF ? "switch off" : P.cur >= R_WORD ? P.r.words >> (P.cur - R_WORD) & 1 ? "remove" : "add" : (P.cur == R_VOCAL && P.r.vocal >= 0) || (P.cur == R_OUT && P.r.out >= 0) || (P.cur == R_WITH && P.r.with[0]) ? "remove" : A[P.cur];
    if (P.edit) w[2] = "cancel";
    else if (!P.ask && P.unsaved && P.st != TMS_SAVES && P.st != TMS_NO_STICK) w[2] = "save choices";
    else w[2] = "back";
}
static int page_tick(long now)
{
    int changed = look(0);
    if (P.song != 1 && P.cur > R_SAVE) { P.cur = P.top = 0; changed = 1; }
    if (now - P.key >= KEEP_MS) return 0;
    if (now - P.alive >= 5000) { P.alive = now; changed = 1; }        /* the menu stays open */
    return changed;
}

/* ---- drawing ---- */
static const char *row_name(int i)
{
    static const char *const N[] = { "Song", "Save on the stick", "Rating", "Suggested trim", "Vocal starts here", "Mix out here", "Great with" };
    static char t[40];
    if (i < R_WORD) return N[i];
    if (i == R_OFF) return "Switch Track Memory off";
    snprintf(t, sizeof t, "%s", tm_word[i - R_WORD]); t[0] = (char)(t[0] - 32);      /* all of them begin with a small letter */
    return t;
}
static const char *save_says(void)
{
    static char t[60];
    if (P.st == TMS_SAVES) return "saving";
    if (P.st == TMS_READS) return "reading the stick";
    if (P.unsaved && P.st != TMS_FAILED && P.st != TMS_NO_STICK) { snprintf(t, sizeof t, "%d song%s not saved yet", P.unsaved, P.unsaved == 1 ? "" : "s"); return t; }
    if (P.st == TMS_NO_STICK) return "no stick with ExtendRR.txt";
    if (P.st == TMS_FAILED) return P.why == TM_FULL ? "the stick is full" : P.why == TM_LOCKED ? "write protected" : P.why == TM_READ_ERR ? "read error, not written" : P.why == TM_NEWER ? "made by a newer ExtendRR" : P.why == TM_MANY ? "too many songs" : "not saved, try again";
    return P.st == TMS_SAVED ? "saved" : "no changes";
}
static void value(char *o, size_t n, int i)
{
    const struct tm_rec *r = &P.r; int at = i == R_VOCAL ? r->vocal : r->out;
    o[0] = 0;
    if (i == R_SONG) snprintf(o, n, "Deck %d", P.deck + 1);
    else if (i == R_SAVE) snprintf(o, n, "%s", save_says());
    else if (i == R_STARS) { if (r->stars) snprintf(o, n, "%d of 5", r->stars); else snprintf(o, n, "none"); }
    else if (i == R_TRIM) { if (r->trim == TM_NO_TRIM) snprintf(o, n, "none"); else snprintf(o, n, r->trim ? "%+d dB" : "0 dB", r->trim); }
    else if (i == R_VOCAL || i == R_OUT) { if (at >= 0) snprintf(o, n, "at %d:%02d", at / 60, at % 60); }
    else if (i == R_WITH) snprintf(o, n, "%s", r->with);
    else if (i < R_OFF) snprintf(o, n, "%s", r->words >> (i - R_WORD) & 1 ? "on" : "");
}
static void draw(const page_pen *p)
{
    ui_surface S = { p->px, p->stride, p->y + p->h }; int X = p->x, Y = p->y, W = p->w, H = p->h, big = W > 400;
    const ui_font *text = big ? &UI_M : &UI_R, *small = big ? &UI_R : &UI_S, *head = big ? &UI_L : &UI_B; char t[160];
    if (!tm_on()) {
        static const char *const L[] = { "Your own notes for a song, shown when it loads:", "short notes, a rating, a trim, a good partner song", "and where the vocal starts. No control is changed.", "Save writes one file to the ExtendRR stick. Your", "rekordbox library is never changed." }; int y = Y + 4;
        ui_text_fit(&S, X, y, W, head, "Track Memory is off", UI_WHITE, UI_BLACK); y += head->h + 12;
        for (unsigned i = 0; i < sizeof L / sizeof *L; i++, y += small->h + (big ? 8 : 5)) ui_text_fit(&S, X, y, W, small, L[i], UI_GREY, UI_BLACK);
        ui_text_fit(&S, X, y + 12, W, text, "PUSH: switch on, until power off", UI_WHITE, UI_BLACK);
        return;
    }
    int h = big ? 30 : 23, top = Y + head->h + small->h + 12, rows = (Y + H - small->h - 6 - top) / h;
    ui_text_fit(&S, X, Y, W, head, P.song == 1 ? P.r.title : P.song ? "This song is not in the library" : "No song on this deck", UI_WHITE, UI_BLACK);
    ui_text_fit(&S, X, Y + head->h + 3, W, small, P.song == 1 ? P.r.artist : P.song ? xrr_browse_running() ? "Track Memory needs a stick exported by rekordbox" : "Switch on Songs > Read USB library, then restart" : "Load a song, or PUSH for the other deck", UI_GREY, UI_BLACK);
    if (P.ask) {
        static const char *const L[2] = { "Save on the stick now", "Later: the notes last until power off" }; int y = top + 10;
        snprintf(t, sizeof t, "Notes of %d song%s are not saved.", P.unsaved, P.unsaved == 1 ? "" : "s"); ui_text_fit(&S, X, y, W, text, t, UI_WHITE, UI_BLACK); y += text->h + 14;
        for (int i = 0; i < 2; i++, y += h) { ui_ink in = ui_row(&S, X - 6, y, W + 6, h, i == P.later ? UI_SELECTED : UI_IDLE, 1); ui_text_fit(&S, X, y + (h - 1 - text->cap) / 2, W - 6, text, L[i], in.text, in.bg); }
        return;
    }
    int n = P.song == 1 ? ROWS : R_SAVE + 1, bar = n > rows, w = W - (bar ? UI_SCROLL + 5 : 0);
    P.top = ui_window(P.top, P.cur, rows, n);
    for (int i = P.top; i < n && i < P.top + rows; i++) {
        int y = top + (i - P.top) * h, on = i >= R_WORD && i < R_OFF && P.r.words >> (i - R_WORD) & 1, ed = P.edit && i == P.edit;
        ui_ink in = ui_row(&S, X - 6, y, w + 6, h, i == P.cur ? UI_SELECTED : UI_IDLE, 1);
        const char *name = row_name(i); int x = X + ui_text_w(text, name) + UI_GAP, r = X + w - 6;
        ui_text(&S, X, y + (h - 1 - text->cap) / 2, text, name, in.text, in.bg);
        value(t, sizeof t, i);
        if (ed) { char b[24]; snprintf(b, sizeof b, "< %.12s >", t); snprintf(t, sizeof t, "%s", b); }
        if (on) { int d = big ? 12 : 9; ui_fill(&S, r - d, y + (h - 1 - d) / 2, d, d, i == P.cur ? in.text : UI_GREEN); continue; }
        int tw = ui_text_w(text, t); if (tw > r - x) tw = r - x;
        if (t[0] && tw > 0) ui_text_fit(&S, r - tw, y + (h - 1 - text->cap) / 2, tw, text, t, ed ? in.text : in.sub, in.bg);
    }
    if (bar) ui_scroll(&S, X + W - UI_SCROLL, top, rows * h - 2, P.top, rows, n);
    ui_text_fit(&S, X, Y + H - small->h, W, small, P.no ? P.no : xrr_cfg_on("warnings", 0) ? "Shown when the song loads. No control is changed" : "To see notes at loading, switch on Warnings", P.no ? UI_WHITE : UI_GREY, UI_BLACK);
}
static const char *page_row(void)
{
    static char t[200]; char v[130];
    if (!tm_on()) return "off";
    if (P.ask) return P.later ? "ask: later" : "ask: save";
    value(v, sizeof v, P.cur); snprintf(t, sizeof t, "%s: %s", row_name(P.cur), v);
    return t;
}
const menu_page xrr_tm_page = { .title = "Track Memory", .open = page_open, .close = page_close, .turn = page_turn, .push = page_push, .back = page_back, .tick = page_tick, .keys = page_keys, .draw = draw, .row = page_row };
