/* setups_draw.c -- ExtendRR: MENU > More > Profiles, its picture (see setups.h; the rows and keys: setups_page.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The rows on the left (small menu: on top), on the right (below) what the one under the cursor is for, what it would change, and in
 * the last lines what a PUSH did, asks, or does now. All on the menu thread.
 */
#include <stdio.h>
#include <string.h>
#include "../../ui/ui.h"
#include "../../ask/page.h"
#include "setups.h"

#define P su_p
static su_item g_list[SU_ITEMS];

static int top_id(void) { return P.level == SL_TOP ? P.cur[SL_TOP] : -1; }
static const char *no_stick(int file)            /* why nothing of the folder is known; NULL = it is */
{
    static const char *const W[] = { [SUF_NO_STICK] = "no stick", [SUF_TWO] = "two sticks", [SUF_BAD] = "not readable" };
    return file >= SUF_NO_STICK && file <= SUF_BAD ? W[file] : NULL;
}
static int full(void) { return su_own_saved() + su_own_more() >= SU_OWN_MOST; }
static void state(int i, char *o, size_t n)      /* the word at the end of a row */
{
    int id = P.level == SL_TOP ? su_id(i) : -1;
    o[0] = 0;
    if (id < 0) { if (P.level == SL_ONE && i == R1_NAME) snprintf(o, n, "%s", su_one()); return; }
    if (id == R_BACK) { if (P.n[id] >= 0) snprintf(o, n, "before %s", su_back_name()); return; }
    if (id == R_SAVE || id == R_NEW || id == R_CHANGE || (id == SU_OWN && !su_own_is(0))) {
        if (P.wait) { if (id == SU_OWN) snprintf(o, n, "reading"); }
        else if (id != R_CHANGE && no_stick(P.file)) snprintf(o, n, "%s", no_stick(P.file));
        else if ((id == R_NEW || (id == R_SAVE && !su_own_is(0))) && full()) snprintf(o, n, "full");
        else if ((id == R_CHANGE && !su_own_saved()) || id == SU_OWN) snprintf(o, n, "none yet");
        else if (id == R_CHANGE && su_own_more()) snprintf(o, n, "%d of %d", su_own_saved(), su_own_saved() + su_own_more());
        else if (id == R_CHANGE) snprintf(o, n, "%d", su_own_saved());
        return;
    }
    if (P.n[id]) snprintf(o, n, P.n[id] == 1 ? "1 change" : "%d changes", P.n[id]);
}
static int there(int i)                          /* 0 = the row is grey */
{
    int id = P.level == SL_TOP ? su_id(i) : -1;
    if (id < 0) return !P.wait;
    if (su_shut(id)) return 0;
    if (id == SU_OWN) return su_own_is(0);
    if (id == R_SAVE || id == R_NEW) return !P.wait && P.file == SUF_HERE && (!full() || (id == R_SAVE && su_own_is(0)));
    if (id == R_CHANGE) return !P.wait && su_own_saved() > 0;
    return id != R_BACK || P.n[id] >= 0;
}
static const char *about(void)                   /* what the row under the cursor is for */
{
    static char t[200]; int id = top_id();
    if ((P.level == SL_NEW || P.level == SL_NAME) && !P.cur[P.level]) return "Write your own name, or choose one from the list below.";
    if (P.level == SL_NEW) return "Saves the current settings as a profile with this name.";
    if (P.level == SL_PICK) return "Overwrite this profile with the current settings, rename it or delete it.";
    if (P.level == SL_NAME) { snprintf(t, sizeof t, "Renames %s to this name.", su_one()); return t; }
    if (P.level == SL_ONE) {
        snprintf(t, sizeof t, P.cur[SL_ONE] == R1_SAVE ? "Overwrites %s with the current settings."
                            : P.cur[SL_ONE] == R1_NAME ? "Another name for %s: write one, or choose one from the list." : "Deletes %s from the stick permanently. The current settings stay the same.", su_one());
        return t;
    }
    if (id == R_BACK) {
        if (P.n[id] < 0) return "Undoes the last profile. There is nothing to undo yet.";
        snprintf(t, sizeof t, "Undoes %s: the settings it changed return to their previous values.", su_back_name());
        return t;
    }
    if (id < SU_N && (id != SU_OWN || su_own_is(0) || (!P.wait && P.file == SUF_HERE))) return su_for(id);
    if (P.wait) return "The folder " SU_DIR " on the stick is being read.";
    switch (P.file) {
    case SUF_NO_STICK: return "Your own profiles are on the ExtendRR stick. Insert that stick.";
    case SUF_TWO:      return "Two sticks with ExtendRR.txt are plugged in. Remove one, then open this page again.";
    case SUF_BAD:      return "The folder " SU_DIR " on the stick cannot be read. The log says why.";
    }
    if (id == R_CHANGE && su_own_saved()) return "Overwrite, rename or delete one of your own profiles.";
    if (id == R_CHANGE) return "You have no profiles of your own yet. The two rows above make one.";
    if (id == R_SAVE && (su_own_is(0) || !full())) return "Saves the current settings as " SU_FIRST ", a small file in " SU_DIR " on the stick. Copy it to share it.";
    if (full()) return "You have 12 profiles, the most this list can hold. Delete or overwrite one.";
    return "Saves the current settings as a new profile with a name you choose. " SU_FIRST " is unchanged.";
}

/* ---- text ---- */
/* in lines, broken at the blanks, at most `most` of them; -> y below it */
static int para(const ui_surface *s, int x, int y, int w, int most, const ui_font *f, int step, const char *t, uint16_t c)
{
    char b[128];
    for (; *t && most > 0; most--, y += step) {
        size_t good = 0;
        for (size_t n = 0; n < sizeof b - 1; n++) {
            if (t[n] == ' ' || !t[n]) { memcpy(b, t, n); b[n] = 0; if (good && ui_text_w(f, b) > w) break; good = n; }
            if (!t[n]) break;
        }
        if (!good) good = strlen(t) < sizeof b ? strlen(t) : sizeof b - 1;
        memcpy(b, t, good); b[good] = 0;
        ui_text_fit(s, x, y, w, f, b, c, UI_BLACK);
        for (t += good; *t == ' '; t++) { }
    }
    return y;
}
/* "Sections ON, Bar numbers ON, and 4 more": whole names only */
static int list(const ui_surface *s, int x, int y, int w, int most, const ui_font *f, int step, const su_item *it, int n)
{
    char line[160] = "", one[64], more[24];
    if (most < 1) return y;
    for (int i = 0; i < n; i++) {
        size_t l = strlen(line);
        su_say(&it[i], one, sizeof one - 2); strcat(one, i < n - 1 ? "," : "");
        snprintf(more, sizeof more, " and %d more", n - i);
        int room = w - (most == 1 && i < n - 1 ? ui_text_w(f, " and 99 more") : 0);
        snprintf(line + l, sizeof line - l, l ? " %s" : "%s", one);
        if (!l || ui_text_w(f, line) <= room) continue;
        line[l] = 0;
        if (most == 1) { l -= l && line[l - 1] == ','; snprintf(line + l, sizeof line - l, "%s", more); break; }
        ui_text_fit(s, x, y, w, f, line, UI_WHITE, UI_BLACK); y += step; most--;
        snprintf(line, sizeof line, "%s", one);
    }
    if (line[0]) { ui_text_fit(s, x, y, w, f, line, UI_WHITE, UI_BLACK); y += step; }
    return y;
}
/* the last lines when they are not just the key: what a PUSH did or asks, or why it does nothing. "" = nothing */
static const char *last(uint16_t *c)
{
    static char t[96]; int id = top_id();
    *c = UI_AMBER;
    if (P.said[0]) { *c = P.good ? UI_GREEN : UI_AMBER; return P.said; }
    if (P.wait && P.level) return "Saving. Do not remove the stick.";
    if (P.level == SL_TOP ? su_shut(id) : P.club) return !strcmp(su_back_name(), su_name(SU_CLUB)) ? "Settings are locked. The last row undoes CLUB" : "Settings are locked. To unlock: MENU > Safety > Lock settings";
    if (P.armed && P.level == SL_ONE) return P.cur[SL_ONE] == R1_SAVE ? "Overwrite this profile? PUSH again: yes. BACK: no" : "Delete this profile permanently? PUSH again: yes. BACK: no";
    if (P.armed && P.level == SL_NAME) return "Rename this profile? PUSH again: yes. BACK: no";
    if (P.armed && id == R_SAVE) return "Replace " SU_FIRST "? PUSH again: yes. BACK: no";
    if (P.armed && P.protection[0]) return "PUSH again to apply. BACK cancels.";
    if (P.armed) return P.plays ? "A DECK PLAYS. PUSH again: yes. BACK: no" : "Settings are locked. PUSH again: yes. BACK: no";
    if (id >= SU_OWN && id < SU_N && su_own_strange(id - SU_OWN)) {
        int odd = su_own_strange(id - SU_OWN);
        *c = UI_GREY;
        snprintf(t, sizeof t, odd == 1 ? "1 line of the file is not known here and was ignored." : "%d lines of the file are not known here and were ignored.", odd);
        return t;
    }
    return "";
}

static void rows(const ui_surface *s, int x, int y, int w, int h, int see, const ui_font *f, const ui_font *small)
{
    char t[40]; int n = su_rows(), cur = su_row(), top = P.top[P.level] = ui_window(P.top[P.level], cur, see, n);
    if (n > see) { ui_scroll(s, x + w - UI_SCROLL, y, see * h - 2, top, see, n); w -= UI_SCROLL + 5; }
    for (int i = top; i < n && i < top + see; i++, y += h) {
        int id = P.level == SL_TOP ? su_id(i) : -1, ok = there(i), end = x + w - UI_GAP;
        ui_ink in = ui_row(s, x, y, w, h, i == cur ? UI_SELECTED : UI_IDLE, ok);
        state(i, t, sizeof t);
        if (id >= 0 && id < SU_N && !P.n[id] && (id != SU_OWN || su_own_is(0))) end = ui_pill(s, end, y, h - 1, "IS SET", UI_ON, in);
        else if (t[0]) end = ui_text_right(s, end, y + (h - 1 - small->cap) / 2, small, t, in.sub, in.bg);
        ui_text_fit(s, x + UI_GAP + 2, y + (h - 1 - f->cap) / 2, end - x - 2 * UI_GAP - 2, f, su_label(i), in.text, in.bg);
    }
}
static void name(const page_pen *p, const ui_surface *s)         /* SL_WRITE: over the whole ground */
{
    const int big = p->w > 400, step = big ? 24 : 16; const ui_font *f = big ? &UI_M : &UI_S; char t[96]; int y = p->y + (big ? 8 : 2); uint16_t c; const char *say = last(&c);
    if (P.from == SL_NEW) snprintf(t, sizeof t, "The name of the new profile"); else snprintf(t, sizeof t, "A new name for %s", su_one());
    ui_text_fit(s, p->x, y, p->w, f, t, UI_GREY, UI_BLACK);
    y = ui_write_draw(s, p->x, y + step + 4, p->w, &P.w, P.from == SL_NEW ? "SAVE" : "DONE", !su_name_bad()) + (big ? 18 : 10);
    y = para(s, p->x, y, p->w, big ? 2 : 3, f, step, say[0] ? say : P.w.at < 0 && P.w.t[0] && su_name_bad() ? su_name_bad() : "TURN to a letter. PUSH enters it, BACK deletes one. SHIFT + TURN moves faster. The left end finishes.", say[0] ? c : UI_WHITE);
}
void su_draw(const page_pen *p)
{
    const ui_surface at = { p->px, p->stride, p->y + p->h }, *s = &at;
    if (P.level == SL_WRITE) { name(p, s); return; }
    const int big = p->w > 400, row = big ? 40 : 24, see = big ? p->h / row : 6, id = top_id();
    const ui_font *f = big ? &UI_M : &UI_S, *g = big ? &UI_R : &UI_S; const int step = big ? 23 : 16, gs = big ? 20 : 15;
    int x = big ? p->x + 412 : p->x, w = big ? p->w - 412 : p->w, y = big ? p->y + 8 : p->y + see * row + 7, end = p->y + p->h;
    uint16_t c; char t[40]; const char *say = last(&c);
    rows(s, p->x - 6, p->y, big ? 398 : p->w + 12, row, see, big ? &UI_M : &UI_R, big ? &UI_R : &UI_S);
    if (big) { ui_fill(s, p->x + 400, p->y, 1, p->h, UI_LINE); ui_text_fit(s, x, y, w, &UI_L, su_label(su_row()), UI_WHITE, UI_BLACK); y += 40; }
    if (P.level == SL_TOP && P.protection[0]) {
        y = para(s, x, y, w, 2, f, step, P.protection, UI_AMBER);
        if (big) y += 4;
    }
    y = para(s, x, y, w, big ? 5 : 2, f, step, about(), big ? UI_WHITE : UI_GREY) + (big ? 10 : 3);
    const int lines = big ? 3 : ui_text_w(f, say) > w ? 2 : 1, foot = lines * step;      /* so much stays free for the last lines */
    if (id >= 0 && id != R_SAVE && id != R_NEW && id != R_CHANGE && (id != SU_OWN || su_own_is(0)) && P.n[id] >= 0) {
        int room = (end - foot - y - (big ? 24 : 0)) / gs, all = P.n[id] ? id == R_BACK ? su_back(g_list) : su_changes(id, g_list) : 0;
        if (!all) para(s, x, y, w, room < 2 ? room : 2, g, gs, id == R_BACK ? "Nothing to undo: all settings already have their previous values." : id >= SU_OWN && !su_own_items(id - SU_OWN, g_list) ? "Nothing in the file is known here." : "Your settings already match. Nothing would change.", UI_GREY);
        else {
            snprintf(t, sizeof t, all == 1 ? "Changes 1 setting:" : "Changes %d settings:", all);
            if (big) { ui_text(s, x, y, g, t, UI_GREY, UI_BLACK); y += 24; }
            list(s, x, y, w, room, g, gs, g_list, all);
        }
    } else if ((id == R_SAVE || id == R_NEW || P.level == SL_NEW) && !say[0]) para(s, x, y, w, big ? 3 : 2, g, gs, "Never in a profile: Player settings, tests, and what mixes for you.", UI_GREY);
    if (say[0]) para(s, x, end - foot + (big ? 4 : 2), w, lines, f, step, say, c);
    else if (su_does()) ui_hint(s, x, end - step + (big ? 0 : 2), UI_I_PUSH, NULL, su_does(), UI_CYAN);
}
