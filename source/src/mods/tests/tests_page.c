/* tests_page.c -- ExtendRR: MODS menu > More > Tests: every test in one list, each with a card (see tests.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * A page of ask/page.h. The list says of each test how long it takes, whether two songs must play (the note) and how it went last;
 * below it stands what it does. PUSH opens its card: what to do, a choice where the test has one, and PUSH again starts it and
 * closes the menu. BACK goes one step back. Under the tests stand the tools: the live log, the terminal, a look inside.
 *
 * Above them all stands the test mode, which says how many tests there are, and its card changes it (`test_profile`, core/features.c).
 *
 * A test or a tool that is not in this build or not in this test mode has no line. What a row of ../menu/settings.c says about a test (its choices, whether it
 * can run now) is asked there, so a test that another file changes needs no change here.
 */
#include "../../core/xrr.h"
#include "../../ui/ui.h"
#include "../../ask/page.h"
#include "../../ask/settings.h"
#include "../../ask/saveline.h"
#include "../gfxtest/gfxtest.h"
#include "../injaudit/injaudit.h"
#include "need.h"
#include "tests.h"
#include "chipsum.h"
#include "../../core/features.h"

XRR_MAY_LACK(xrr_test_profile);                /* core/features.h */
XRR_MAY_LACK(xrr_test_profile_name);
XRR_MAY_LACK(xrr_left_out_key);

/* over the whole screen everything is a size larger */
static struct { int row, foot, step; const ui_font *name, *text; } Z = { 22, 72, 16, &UI_R, &UI_S };
static void sizes(int big) { Z.row = big ? 29 : 22; Z.foot = big ? 72 : 72; Z.step = big ? 21 : 16; Z.name = big ? &UI_M : &UI_R; Z.text = big ? &UI_R : &UI_S; }
struct row { int test; const char *name, *time, *what, *how; uint8_t songs, one; };        /* one: in the second list, "One test at a time" */
enum { TOOL = 100, MODE, MORE };                       /* test: a page of the menu, by its name; the test mode */
/* how = NULL: what the card says about the decks is in need.c, with what the test needs of them */
static const struct row ROW[] = {
    { TS_QUICK,    "Quick check", "1 min", "Sticks, screen and sound. You only wait.", "PUSH starts it. Best while two songs play.", 0, 0 },
    { TS_ALL,      NULL, "", "", NULL, 1, 0 },  /* its words: said_now */
    { TS_FULL,     "Full hands-on", "12 min", "Tests the whole player. At the end you press every button once.", NULL, 1, 0 },
    { TS_CONTROLS, NULL, "2 min",  "You press every button, knob, fader and wheel once. The log gets the map of the keys.", NULL, 0, 0 },
    { TS_HARD,     "Hardware check", "", "The graphics chip, screen work and the speed for live stems.", "It asks before it starts. PUSH there stops both decks. Two songs start later.", 1, 0 },
    { MORE,        "One test at a time", "", "Every test on its own, and the test mode.", "", 0, 0 },
    { TS_STICK,    NULL, "10 s",   "How fast each stick is.", NULL, 0, 1 },
    { TS_SCREEN,   NULL, "15 s",   "How many frames per second the screen shows.", NULL, 0, 1 },
    { TS_SOUND,    NULL, "30 s",   "Looks for gaps in the sound.", NULL, 0, 1 },
    { TS_LIGHTS,   NULL, "10 s",   "The four COLOR FX buttons light up, one after the other.", NULL, 0, 1 },
    { TS_HEADROOM, NULL, "5 min",  "How much of the processor and the memory is free, on every screen.", NULL, 1, 1 },
    { TS_DECKTEST, NULL, "8 min",  "Can it play 3 decks? And 4? You do not hear decks 3 and 4.", NULL, 1, 1 },
    { TS_DECKDEMO, NULL, "",       "Shows the screens for 3 and 4 decks. You do not hear decks 3 and 4.", NULL, 0, 1 },
    { TS_PROFILE,  NULL, "6 min",  "How much work each screen and each effect is. The numbers go into the log.", NULL, 1, 1 },
    { TS_SAVINGS,  NULL, "13 min", "What makes the player lighter, measured. Not during a set.", NULL, 1, 1 },
    { TS_CHIP,     NULL, "2 min",  "What the player's graphics chip can do. Nothing of it is shown.", NULL, 0, 1 },
    { TS_SCREENWORK, NULL, "30 s", "How much of the stock screen is copied, and how much of it changed.", NULL, 1, 1 },
    { TS_STEMS,    NULL, "8 s",    "What the processor has to spare for live stems, with every deck that plays.", NULL, 0, 1 },
    { TS_CHIPSUM,  NULL, "",       "Can the 3D chip do live-stem arithmetic? At home only: the picture may stop until power off.", "First Device info. Then Checked GEMM, decks stopped. Only then GEMM + two decks. BACK stops.", 0, 1 },
    { TS_INJECT,   NULL, "2 min",  "Can a library be brought into this player safely? It only reads, and writes what it finds into the log.", NULL, 0, 1 },
    { MODE,        "Test mode", "", "Which tests there are.", "It counts from the next power-on. No test starts automatically.", 0, 1 },
    { TOOL, "Live log",    "", "The last lines of the log, live.", "", 0 },
    { TOOL, "Terminal",    "", "Choose a command, read about the player. It only reads.", "", 0 },
    { TOOL, "Look inside", "", "Processor, temperature, memory and files. It only reads.", "", 0 },
};
#define ROWS ((int)(sizeof ROW / sizeof *ROW))
static const char *const KEY[TS_HARD + 1] = { "fullcheck", "headroom", "decktest", "deckdemo", "profile", "tests", "tests", "tests", "tests", "fullcheck", "gfxtest", "gfxtest", "profile", "inject_audit", "tests", "tests", "tests", "tests", "tests" };      /* the module that has to run for it */
static const char *key_of(int test) { return test == TS_SAVINGS ? "find_savings" : KEY[test]; }                /* and its setting */
static struct { int cur, top, card, choice, no, one; } P;      /* no: it could not start. one: the second list */
static int row_of(int test) { for (int i = 0; i < ROWS; i++) if (ROW[i].test == test) return i; return 0; }

static const char *name_of(const struct row *r) { return r->name ? r->name : r->test == TS_ALL ? ts_all_name(1) : r->test < TS_N ? ts_name[r->test] : ""; }
static struct row said_now(int i)                /* the line as it is in this test mode. The menu's thread only */
{
    static const char *const MANY[] = { "No test", "One test", "Two tests", "Three tests", "Four tests", "Five tests", "Six tests" };
    static char time[16], what[64]; struct row r = ROW[i]; int n;
    if (!r.how) r.how = nd_test(r.test == TS_SAVINGS && xrr_gx_offered && xrr_gx_offered() ? TS_CHIP : r.test)->card;       /* with the graphics chip in it, both decks stop first, and it asks */
    if (r.test == TS_FULL && xrr_module_switch("decktest", &n) == -2) r.time = "9 min";       /* test mode SUPPORT: without the decks */
    if (r.test == TS_HARD) { snprintf(time, sizeof time, "%d min", ts_hard_minutes()); r.time = time; }
    if (r.test == TS_CHIPSUM) { r.time = "20-75 s"; }
    if (r.test != TS_ALL) return r;
    n = ts_all_count(); n = n < 0 ? 0 : n > 6 ? 6 : n;
    snprintf(time, sizeof time, "%d min", ts_all_minutes()); snprintf(what, sizeof what, "%s, one after the other. You only wait.", MANY[n]);
    r.time = time; r.what = what; r.songs = ts_all_songs() != 0;
    return r;
}
static const char *const CS_CHOICES[] = { "Device info only", "Checked GEMM", "GEMM + 2" };
static int setting_of(int i);
static int here(int i)                           /* it is in this build */
{
    int on;
    if (ROW[i].test == TOOL) return set_page(ROW[i].name) > 0;
    if (ROW[i].test == MORE) return 1;
    if (ROW[i].test == TS_ALL && !ts_all_songs()) return 0;             /* then it is the quick check */
    if (ROW[i].test == TS_HARD && ts_hard_minutes() < 2) return 0;      /* the graphics chip and screen work are left out */
    if (ROW[i].test == MODE) return xrr_test_profile && xrr_test_profile_name && setting_of(i) >= 0;
    if (ROW[i].test == TS_FULL && xrr_left_out_key && xrr_left_out_key("fullcheck")) return 0;       /* the module is there, for Controls */
    if ((ROW[i].test == TS_SCREENWORK || ROW[i].test == TS_CHIP) && !(xrr_gx_offered && xrr_gx_offered())) return 0;       /* test mode DEVELOPER */
    if (ROW[i].test == TS_CHIPSUM && !(cs_offered && cs_offered())) return 0;                               /* only with the helper of a private test stick */
    if (ROW[i].test == TS_INJECT && !(xrr_ia_offered && xrr_ia_offered())) return 0;                       /* the same: inject_audit = on */
    return xrr_module_switch(ROW[i].test >= TS_N ? "tests" : KEY[ROW[i].test], &on) != -2;
}
static int refused(int i) { int on; return ROW[i].test < TOOL && xrr_module_switch(ROW[i].test >= TS_N ? "tests" : KEY[ROW[i].test], &on) == -1; }
static int list(int *o) { int n = 0; for (int i = 0; i < ROWS; i++) if (here(i) && ROW[i].one == P.one) o[n++] = i; return n; }
static int setting_of(int i)                     /* its row in settings.c, when that has a choice to make; -1 = there is only one way */
{
    const char *key = ROW[i].test == MODE ? "test_profile" : ROW[i].test < TS_N ? key_of(ROW[i].test) : "";
    if (ROW[i].test > TS_PROFILE && ROW[i].test != TS_SAVINGS && ROW[i].test != MODE) return -1;
    for (int k = 0; k < set_count(); k++) if (!strcmp(set_at(k)->key, key)) return k;
    return -1;
}
static int choices(int i) { if (ROW[i].test == TS_CHIPSUM) return 3; int k = setting_of(i); return k < 0 ? 1 : set_choices(k) - (ROW[i].test != MODE); }       /* without "off"; the test mode has none */
static int mode_next(void) { int k = set_now(setting_of(row_of(MODE))); return k < 0 ? 0 : k; }      /* the one from the next power-on */
static void mode_line(char *o, size_t n)         /* what counts now, and what comes */
{
    char v[24]; int more = mode_next() != xrr_test_profile();
    set_text(setting_of(row_of(MODE)), xrr_test_profile(), v, sizeof v); snprintf(o, n, "%s: %s%s", more ? "Now" : "On now", v, more ? ". Next power-on: " : "");
    if (more) { set_text(setting_of(row_of(MODE)), mode_next(), v, sizeof v); snprintf(o + strlen(o), n - strlen(o), "%s", v); }
}

/* ---- keys ---- */
static void page_open(void) { P.card = P.no = P.one = 0; if (ROW[P.cur].one) P.cur = row_of(MORE); }
static int page_turn(int d, int fast)
{
    int at[ROWS], n = list(at);
    if (P.card) {
        int to = P.choice + d, most = choices(P.cur);
        if (to < 1 || to > most) return 0;
        P.choice = to; return 1;
    }
    int k = 0;
    while (k < n - 1 && at[k] < P.cur) k++;
    int to = k + (fast ? 3 * d : d);
    to = to < 0 ? 0 : to >= n ? n - 1 : to;
    if (n < 1 || at[to] == P.cur) return 0;
    P.cur = at[to];
    return 1;
}
static int page_push(void)
{
    const struct row *r = &ROW[P.cur];
    if (!here(P.cur)) return 0;
    if (r->test == MORE) { P.one = 1; P.top = 0; P.cur = row_of(TS_STICK); return 1; }
    if (r->test == TOOL) return PAGE_GO(set_page(r->name));
    if (!P.card) { P.card = 1; P.no = 0; P.choice = r->test == MODE ? mode_next() + 1 : 1; return 1; }
    if (refused(P.cur)) return 0;
    if (r->test == MODE) { P.no = set_apply(setting_of(P.cur), P.choice - 1) != 0; return 1; }       /* it is written on the stick; the card says how that went */
    if (ts_start(r->test, P.choice)) { P.no = 1; return 1; }
    xrr_log("TESTS_PAGE starts %s", name_of(r));
    P.card = 0;
    return PAGE_LEAVE;
}
static int page_back(void)
{
    if (P.card) { P.card = 0; return 1; }
    if (!P.one) return 0;
    P.one = P.top = 0; P.cur = row_of(MORE);
    return 1;
}
static int page_tick(long now)                   /* a result that comes while somebody looks */
{
    static long at; struct ts_result r; static int32_t had[TS_N]; static int saved; char t[8];
    int changed = 0, st = savelog_line_said ? savelog_line_said(t, sizeof t) : 0;
    if (now - at < 500) return 0;
    at = now;
    for (int i = 0; i < TS_N; i++) { ts_result(i, &r); if (r.grade != had[i]) { had[i] = r.grade; changed = 1; } }
    if (st != saved) { saved = st; changed |= ROW[P.cur].test == MODE; }
    return changed;
}
static void page_keys(const char *w[3])
{
    w[0] = !P.card ? "choose" : choices(P.cur) > 1 ? "choose" : NULL;
    w[1] = !P.card ? "open" : refused(P.cur) ? NULL : ROW[P.cur].test == MODE ? "save" : "start";
    w[2] = P.card && P.one ? "test list" : P.card || P.one ? "tests" : "back";
}

/* ---- drawing ---- */
static const char *const WORD[] = { "NOT TESTED", "OK", "LOOK AT THIS" };
static uint16_t ink(int grade) { return grade == TG_OK ? UI_GREEN : grade == TG_LOOK ? UI_AMBER : UI_DIM; }
static int para(const ui_surface *s, int x, int y, int w, const ui_font *f, int step, const char *t, uint16_t c)      /* in lines, broken at the blanks; -> y below it */
{
    char b[160];
    while (*t) {
        size_t n = 0, good = 0;
        for (;; n++) {
            if (t[n] == ' ' || !t[n]) {
                if (n >= sizeof b) break;
                memcpy(b, t, n); b[n] = 0;
                if (good && ui_text_w(f, b) > w) break;
                good = n;
                if (!t[n]) break;
            }
        }
        memcpy(b, t, good); b[good] = 0;
        ui_text_fit(s, x, y, w, f, b, c, UI_BLACK);
        y += step; t += good;
        while (*t == ' ') t++;
    }
    return y;
}
static void facts(const struct row *r, char *o, size_t n)
{
    snprintf(o, n, "%s%s%s", r->time, r->time[0] ? ". " : "", r->test == TOOL ? "" : r->songs ? "It needs two songs that play." : "You do not hear it.");
}
static void draw_list(const ui_surface *s, const page_pen *p)
{
    int at[ROWS], n = list(at), rows = (p->h - Z.foot) / Z.row, cur = 0, bar = n > rows, w = p->w - (bar ? UI_SCROLL + 5 : 0);
    struct ts_result r; char t[96];
    for (int k = 0; k < n; k++) if (at[k] <= P.cur) cur = k;
    if (!n) return;
    P.cur = at[cur];
    P.top = ui_window(P.top, cur, rows, n);
    for (int k = P.top; k < n && k < P.top + rows; k++) {
        const struct row ow = said_now(at[k]), *o = &ow; int y = p->y + (k - P.top) * Z.row, r_ = p->x + w - 6, mid = y + (Z.row - 1 - Z.text->cap) / 2;
        ui_ink in = ui_row(s, p->x - 6, y, w + 6, Z.row, k == cur ? UI_SELECTED : UI_IDLE, 1);
        ui_text(s, p->x, y + (Z.row - 1 - Z.name->cap) / 2, Z.name, name_of(o), in.text, in.bg);
        if (o->test == MODE) { set_text(setting_of(at[k]), -1, t, sizeof t); ui_text_right(s, r_, mid, Z.text, t, k == cur ? in.text : mode_next() != xrr_test_profile() ? UI_AMBER : in.sub, in.bg); continue; }
        if (o->test == TOOL || o->test == MORE) { ui_icon(s, r_ - ui_icon_w(UI_I_MORE), y + (Z.row - 1 - ui_icon_h(UI_I_MORE)) / 2, UI_I_MORE, in.text); continue; }
        if (o->test < TS_N && o->test != TS_DECKDEMO) {
            ts_result(o->test, &r);
            const char *word = refused(at[k]) ? "NOT HERE" : WORD[r.grade];
            int x = ui_text_right(s, r_, mid, Z.text, word, k == cur ? in.text : r.grade ? ink(r.grade) : in.sub, in.bg);
            if (r.grade) ui_fill(s, x - 10, mid + 1, 6, Z.text->cap - 2, ink(r.grade));
        }
        int x = o->test >= TS_N ? r_ : p->x + w - 128;
        if (o->time[0]) x = ui_text_right(s, x, mid, Z.text, o->time, in.sub, in.bg);
        if (o->songs && o->test < TS_N) ui_icon(s, x - UI_GAP - ui_icon_w(UI_I_NOTE), y + (Z.row - 1 - ui_icon_h(UI_I_NOTE)) / 2, UI_I_NOTE, in.sub);
    }
    if (bar) ui_scroll(s, p->x + p->w - UI_SCROLL, p->y, rows * Z.row - 2, P.top, rows, n);
    const struct row ow = said_now(P.cur), *o = &ow;
    int y = p->y + p->h - Z.foot + 8;
    ui_fill(s, p->x, y - 5, p->w, 1, UI_LINE);
    y = para(s, p->x, y + 2, p->w, Z.text, Z.step, o->what, UI_WHITE);
    if (o->test == TOOL || o->test == MORE) return;
    if (o->test == MODE) { mode_line(t, sizeof t); ui_text_fit(s, p->x, y + 2, p->w, Z.text, t, UI_GREY, UI_BLACK); return; }
    r.grade = 0; r.text[0] = 0;
    if (o->test < TS_N) ts_result(o->test, &r);
    if (r.text[0]) { snprintf(t, sizeof t, "Last time: %s", r.text); ui_text_fit(s, p->x, y + 2, p->w, Z.text, t, r.grade ? ink(r.grade) : UI_GREY, UI_BLACK); }
    else { facts(o, t, sizeof t); ui_text_fit(s, p->x, y + 2, p->w, Z.text, t, UI_GREY, UI_BLACK); }
}
static void draw_mode(const ui_surface *s, const page_pen *p)      /* the card of the test mode */
{
    static const char *const BRINGS[] = { "The quick tests of the player, Lights and Controls. For normal use.",
        "Also Full check, the headroom test, the performance profile and Find savings. For finding a fault and for bug reports.",
        "Also the deck test, Screen work, Graphics chip and the probes. The logs are on. For work on " XRR_PRODUCT " itself." };
    const struct row *o = &ROW[P.cur]; char t[128], h[160]; int set = setting_of(P.cur), k = P.choice < 1 ? 0 : P.choice > 3 ? 2 : P.choice - 1;
    int y = p->y + 4, gap = Z.row > 22 ? 34 : 26, foot = p->y + p->h - 30, x = p->x, st = SL_NOTHING;
    ui_text(s, p->x, y, Z.row > 22 ? &UI_L : &UI_B, name_of(o), UI_WHITE, UI_BLACK);
    y = para(s, p->x, y + gap, p->w, Z.text, Z.step + 1, BRINGS[k], UI_WHITE) + 6;
    y = para(s, p->x, y, p->w, Z.text, Z.step + 1, o->how, UI_WHITE) + 6;
    mode_line(t, sizeof t);
    y = para(s, p->x, y, p->w, Z.text, Z.step + 1, t, UI_GREY) + 6;
    if (P.no) { snprintf(t, sizeof t, "%.120s", set_help(set, h, sizeof h)); st = SL_NOT; } else if (savelog_line_said) st = savelog_line_said(t, sizeof t);
    if (st != SL_NOTHING) para(s, p->x, y, p->w, Z.text, Z.step + 1, t, st == SL_NOT ? UI_AMBER : st == SL_SAVED ? UI_GREEN : UI_WHITE);
    ui_fill(s, p->x, foot - 8, p->w, 1, UI_LINE);
    for (int c = 0; c < choices(P.cur); c++) { char v[24]; set_text(set, c, v, sizeof v); x = p->chip(x, foot, v, c == k ? PEN_NOW : PEN_PLAIN) + UI_GAP; }
    ui_hint(s, p->x + p->w - ui_hint_w(UI_I_PUSH, NULL, "save"), foot + 6, UI_I_PUSH, NULL, "save", UI_WHITE);
}
static void draw_card(const ui_surface *s, const page_pen *p)
{
    if (ROW[P.cur].test == MODE) { draw_mode(s, p); return; }
    const struct row ow = said_now(P.cur), *o = &ow; struct ts_result r; char t[96];
    int y = p->y + 4, most = choices(P.cur), set = setting_of(P.cur);
    ui_text(s, p->x, y, Z.row > 22 ? &UI_L : &UI_B, name_of(o), UI_WHITE, UI_BLACK);
    y = para(s, p->x, y + (Z.row > 22 ? 34 : 26), p->w, Z.text, Z.step + 1, o->what, UI_WHITE) + 6;
    y = para(s, p->x, y, p->w, Z.text, Z.step + 1, o->how, UI_WHITE) + 6;
    facts(o, t, sizeof t);
    y = para(s, p->x, y, p->w, Z.text, Z.step + 1, t, UI_GREY) + 6;
    r.grade = 0; r.text[0] = 0;
    if (o->test < TS_N) ts_result(o->test, &r);
    if (r.text[0]) { ui_text(s, p->x, y, Z.text, "Last time", UI_GREY, UI_BLACK); y = para(s, p->x + (Z.row > 22 ? 96 : 74), y, p->w - (Z.row > 22 ? 96 : 74), Z.text, Z.step + 1, r.text, r.grade ? ink(r.grade) : UI_GREY); }
    int foot = p->y + p->h - 30, x = p->x;
    ui_fill(s, p->x, foot - 8, p->w, 1, UI_LINE);
    if (refused(P.cur)) { ui_text_fit(s, x, foot + 6, p->w, Z.text, "This test does not run on this player.", UI_AMBER, UI_BLACK); return; }
    if (P.no) { ui_text_fit(s, x, foot + 6, p->w, Z.text, "It cannot start now. Stop the other test first.", UI_AMBER, UI_BLACK); return; }
    for (int k = 1; most > 1 && k <= most; k++) {
        char v[24]; if (o->test == TS_CHIPSUM) snprintf(v, sizeof v, "%s", CS_CHOICES[k - 1]); else set_text(set, k, v, sizeof v);
        x = p->chip(x, foot, v, k == P.choice ? PEN_NOW : PEN_PLAIN) + UI_GAP;
    }
    ui_hint(s, p->x + p->w - ui_hint_w(UI_I_PUSH, NULL, "start"), foot + 6, UI_I_PUSH, NULL, "start", UI_WHITE);
}
static void draw(const page_pen *p)
{
    const ui_surface s = { p->px, p->stride, p->y + p->h };
    sizes(p->stride > 500);
    if (P.card) draw_card(&s, p); else draw_list(&s, p);
}
static const char *page_row(void) { static char t[40]; if (!P.card) return name_of(&ROW[P.cur]); snprintf(t, sizeof t, "card %d", P.choice); return t; }
const menu_page xrr_tests_page = { "Tests", page_open, NULL, page_turn, page_push, page_back, page_tick, page_keys, draw, NULL, NULL, NULL, NULL, page_row };
