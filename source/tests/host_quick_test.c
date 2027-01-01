/* host_quick_test.c -- ExtendRR: host test of the quick settings line of CDJ View and VJ View (src/mods/cdjview/cdjview_quick.c)
 * with the menu's own table (settings.c) and the core's own settings (xrr_core.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * See tests/host.h. Needs the MODS menu in the tree. Under ThreadSanitizer it is the race test of the three threads.
 *   cc -g -O1 -w -fsanitize=undefined -o /tmp/quick tests/host_quick_test.c -lpthread && /tmp/quick
 */
#include "host.h"
#include "host_core.h"
#include "../src/platform/input.h"
#include "../src/platform/stockkey.h"
/* the view, the menu and the modules behind the table */
enum { LV_N_TEST = 64 };
static int t_view, t_menu, t_parts, t_screens, t_box;     /* 0 the player's screen, 1 CDJ View, 2 VJ View; the menu is open; times cdjv_parts ran; the box of screens is up; a mod's box is up */
static int get(int *p) { return __atomic_load_n(p, __ATOMIC_RELAXED); }
static void put(int *p, int v) { __atomic_store_n(p, v, __ATOMIC_RELAXED); }
struct cdjv_guest;
int  xrr_cdjview_shows_any(void) { return get(&t_view) != 0; }
int  xrr_cdjview_shows(const struct cdjv_guest *g) { return !g && get(&t_view) == 1; }
int  xrr_page_open(void) { return get(&t_menu); }
static int t_line, t_grid = 1, t_opened, t_rule = 1, t_on = 1; static char t_says[40];       /* a mod's line is up; the player can go to GRID ADJUST; how often it was sent there; the key alone is ours; all mods on; the readout */
int  cdjv_push_ours(void) { return !get(&t_menu) && !get(&t_box); }
int  cdjv_knob_ours(void) { return !get(&t_menu) && !get(&t_box) && !get(&t_line); }
int  xrr_screen_keys(void) { return get(&t_rule); }
int xrr_mark_alone(void) { return get(&t_rule); }      /* platform/panels.c */
int  rrp_stock_can_open(int what) { return what == RRP_OPEN_GRID ? get(&t_grid) : -1; }
int  rrp_stock_open(int what) { if (what != RRP_OPEN_GRID || get(&t_grid) != 1) return -1; put(&t_opened, get(&t_opened) + 1); return 0; }
void xrr_say(const char *t) { snprintf(t_says, sizeof t_says, "%s", t); }
int  xrr_shift_switching(void) { return t_screens; }
void cdjv_parts(void) { t_parts++; }
static int t_songs;                           /* the song info lies over the decks */
int  cdjv_info_up(void) { return get(&t_songs); }
void cdjv_info_done(void) { put(&t_songs, 0); }
int  cdjv_classic(void) { char v[16]; return xrr_cfg("cdjview_look", v, sizeof v) && !strcmp(v, "classic"); }
int  xrr_cdjview_dj(void) { return get(&t_view) == 2 && xrr_cfg_on("vj_decks", 0); }
const char *xrr_cdjview_why(int view) { (void)view; return NULL; }
int  xrr_cfx_info(int *b, int *n, int *on) { *b = *on = 0; *n = 1; return 0; }
int  xrr_cfx_bank_fx(int bank, const char **fx) { (void)bank; (void)fx; return 0; }
static int t_live[64];                        /* what a push chose, as the real ones keep it */
int  live_now(int l) { return t_live[l & 63]; }
int  live_choices(int l) { (void)l; return 2; }
void live_text(int l, int k, char *out, size_t n) { (void)l; (void)k; snprintf(out, n, "-"); }
int  live_apply(int l, int k) { t_live[l & 63] = k; return 0; }
const char *live_help(int l) { (void)l; return NULL; }
const char *xrr_radio_help(int row) { (void)row; return NULL; }      /* with Radio in the tree the table asks it */
static int t_switch(const char *name, int *on) { (void)name; *on = 1; return 1; }
static const char *t_state(int i, int *st) { *st = 1; return i ? "visualiser" : "cdjview"; }        /* the two modules run: else their rows can't be changed */
static int t_count(void) { return 2; }
static int t_loaded(int i) { (void)i; return 1; }
#define xrr_module_switch t_switch
#define xrr_module_state t_state
#define xrr_module_count t_count
#define xrr_module_loaded t_loaded
int live_clips(void) { return 0; }                /* menu/live.c: no film on the stick */
#include "../src/mods/menu/settings.c"
const menu_page *filled(int page) { (void)page; return NULL; }
#include "../src/mods/cdjview/cdjview_quick.c"

int  xrr_cdjview_info(int *mode) { char v[16]; *mode = get(&t_view) == 2 ? 3 : !xrr_cfg("cdjview_layout", v, sizeof v) || !strcmp(v, "stacked") ? 4 : !strcmp(v, "vertical") ? 5 : !strcmp(v, "single") ? 2 : 1; return 0; }
static struct cdjv_quick L;                /* what the view would draw */
static int t_auto; int xrr_automix_knob(int turn) { (void)turn; return t_auto; }
static int key(unsigned id, unsigned op, int shift, int turn)
{
    uint8_t b[32] = { 0 }; int32_t v = turn; memcpy(b + 12, &v, 4);
    return cdjv_quick_key(id, op, shift, b);
}
static int press(unsigned id, int shift) { int a = key(id, RRP_OP_DOWN, shift, 0), b = key(id, RRP_OP_UP, shift, 0); return a == b ? a : -1; }
static int push(int shift) { return press(RRP_KEY_KNOB, shift); }
static int turn(int by) { return key(RRP_KEY_KNOB, RRP_OP_TURN, 0, by); }
static int beat(int by) { return press(by > 0 ? RRP_KEY_BEATNEXT : RRP_KEY_BEATPREV, 0); }      /* the next value, the one before */
static void look(void) { xrr_cdjview_quick_tick(xrr_now_ms()); cdjv_quick_get(&L); }
static void shut(void) { press(RRP_KEY_BACK, 0); look(); }
static int plain(const char *t) { for (; *t; t++) if (*t >= 'a' && *t <= 'z') return 0; return 1; }
static int row_is(int k, const char *label) { char t[16]; capitals(t, sizeof t, label); return !strcmp(L.row[k].label, t); }

static void test_open(void)
{
    t_view = 1; look();
    CHECK(!L.n && !turn(1), "Q1 closed: no line, turning is the view's");
    CHECK(push(0) == 1 && (look(), L.n > 0), "Q2 a plain push is kept from the player and opens the line"); shut();
    t_menu = 1; CHECK(push(1) == 0 && push(0) == 0, "Q3 the MODS menu is open: its push"); t_menu = 0;
    t_view = 0; CHECK(push(1) == 0 && push(0) == 0, "Q4 the player's own screen: its push"); t_view = 1;
    t_screens = 1; CHECK(push(1) == 0 && (look(), !L.n), "Q4b the box of screens is up: its push"); t_screens = 0;
    CHECK(key(RRP_KEY_KNOB, RRP_OP_DOWN, 0, 0) == 1, "Q4c"); t_screens = 1; CHECK(key(RRP_KEY_KNOB, RRP_OP_UP, 0, 0) == 1, "Q4d it comes up during a push that is ours: the rest of that push is ours too"); t_screens = 0;
    look(); int parts = t_parts; CHECK(push(1) == 1 && xrr_cdjview_quick_open() && (look(), L.n > 0), "Q5 SHIFT + push opens it");
    CHECK(t_parts == parts, "Q6 opening changes nothing");
    { int at = L.at; CHECK(!key(RRP_KEY_KNOB, RRP_OP_TURN, 1, 1) && (look(), L.n > 0 && L.at == at) && t_parts == parts, "Q6b the line is open: SHIFT + TURN is the choice of screen, as ever"); }
    int ok = 1; for (int i = 0; i < L.n; i++) ok &= L.row[i].label[0] && plain(L.row[i].label) && plain(L.row[i].value) && (L.row[i].kind == CDJV_Q_VALUE) == (L.row[i].value[0] != 0);
    CHECK(ok, "Q7 names and values in capitals, a switch has no value");
    CHECK(press(RRP_KEY_BACK, 0) == 1 && !xrr_cdjview_quick_open() && (look(), !L.n), "Q8 BACK closes it and is kept");
    CHECK(press(RRP_KEY_BACK, 0) == 0, "Q9 the next BACK is the player's");
    push(1); CHECK(press(RRP_KEY_BACK, 1) == 1 && (look(), !L.n), "Q10 SHIFT + BACK closes it too, and is kept: the view stays"); CHECK(press(RRP_KEY_BACK, 1) == 0, "Q10b with nothing over the decks it is the view's own");
    t_songs = 1; CHECK(press(RRP_KEY_BACK, 0) == 0 && t_songs, "Q10c the song info: BACK alone is not ours"); push(1); CHECK(press(RRP_KEY_BACK, 1) == 1 && !t_songs && (look(), !L.n), "Q10d SHIFT + BACK takes the song info and the line in one press"); CHECK(press(RRP_KEY_BACK, 1) == 0, "Q10e and the next is the view's own"); t_songs = t_menu = 1; CHECK(press(RRP_KEY_BACK, 1) == 0 && t_songs, "Q10f the menu or the list over them: it closes first"); t_menu = 0; t_view = 0; CHECK(press(RRP_KEY_BACK, 1) == 0, "Q10g and on another screen it is not ours"); t_view = 1; t_songs = 0;
}
/* platform/panels.c, for one press of TRACK MARK with no panel of ours running: VJ View's decks go or come */
static const struct xrr_panel *t_under; static int t_under_on;
int xrr_panel_under(const struct xrr_panel *p) { t_under = p; return 0; }
int xrr_panel_mark(void) { int u = t_under_on && t_under ? t_under->up() : -1; if (u < 0) return 0; if (u) t_under->hide(); else t_under->show(); return 1; }
static int layout(void) { char v[16]; if (!xrr_cfg("cdjview_layout", v, sizeof v)) return 0; for (int i = 0; i < 4; i++) if (!strcmp(v, (const char *[]){ "stacked", "double", "single", "vertical" }[i])) return i; return -1; }
static int mark(int shift) { return press(RRP_KEY_TRACKMARK, shift); }
static void test_push(void)                /* the knob alone, with no line there */
{
    t_view = 1; shut(); xrr_cfg_set("cdjview_layout", "stacked"); int ok = 1, told = 1, p = t_parts;
    for (int i = 0; i < 4; i++) { g_at = i; ok &= push(0) == 1; look(); ok &= L.n == 6 && row_is(L.at, "Layout") && !layout(); shut(); }
    CHECK(ok && t_parts == p, "Q35 a push opens the settings on Layout, wherever the line was before, and changes nothing");
    push(0); look(); for (int i = 1; i < 4; i++) { ok &= turn(1) == 1; look(); ok &= layout() == i && !strcmp(L.row[L.at].value, (const char *[]){ "STACKED", "DOUBLE", "SINGLE", "VERTICAL" }[i]); } shut();
    CHECK(ok && t_parts == p + 3, "Q36 TURN takes the next layout, at once, and the line says its name"); ok = 1; t_says[0] = 0;
    t_line = 1; for (int i = 0; i < 4; i++) { push(0); look(); ok &= layout() == i; told &= !strcmp(t_says, (const char *[]){ "STACKED", "DOUBLE", "SINGLE", "VERTICAL" }[i]); }
    CHECK(ok && told && !L.n, "Q37 while TURN is another mod's the push alone takes the next layout and says its name"); t_line = 0; int was = layout();
    t_view = 2; CHECK(push(0) == 1 && (look(), layout() == was) && !t_opened, "Q38 in VJ View no other layout"); shut(); t_view = 1;
    key(RRP_KEY_KNOB, RRP_OP_DOWN, 0, 0); look(); later(300); look(); CHECK(layout() == was && !t_opened, "Q39 held: nothing yet");
    later(500); look(); CHECK(t_opened == 1 && layout() == was, "Q40 held for longer: the player's GRID ADJUST, before it is let go");
    later(900); look(); CHECK(key(RRP_KEY_KNOB, RRP_OP_UP, 0, 0) == 1 && (look(), t_opened == 1) && layout() == was, "Q41 once, and letting go does no more and is kept from the player");
    key(RRP_KEY_KNOB, RRP_OP_DOWN, 0, 0); later(900); key(RRP_KEY_KNOB, RRP_OP_UP, 0, 0); look(); CHECK(t_opened == 2 && layout() == was, "Q42 also when our menu's thread was late: it is the time that counts");
    t_grid = 0; t_says[0] = 0; key(RRP_KEY_KNOB, RRP_OP_DOWN, 0, 0); later(900); look(); key(RRP_KEY_KNOB, RRP_OP_UP, 0, 0); look(); CHECK(t_opened == 2 && t_says[0] && layout() == was, "Q43 no song with a grid: it says so"); t_grid = 1;
    key(RRP_KEY_KNOB, RRP_OP_DOWN, 0, 0); t_menu = 1; later(900); key(RRP_KEY_KNOB, RRP_OP_UP, 0, 0); t_menu = 0; look(); CHECK(t_opened == 2 && layout() == was, "Q44 the MODS menu came in between: nothing");
    push(0); t_menu = 1; later(3000); t_menu = 0; look(); CHECK(layout() == was && !L.n, "Q45 nor does a push from before the menu open anything after");
    push(1); look(); key(RRP_KEY_KNOB, RRP_OP_DOWN, 0, 0); later(900); look(); key(RRP_KEY_KNOB, RRP_OP_UP, 0, 0); look(); CHECK(L.n && t_opened == 2, "Q46 with the line open a push is a push, however long"); shut();
}
static void test_mark(void)                /* TRACK MARK */
{
    static const char *const ROW[] = { "Phase meter", "Waveform colour", "Sections", "Layout", "Deck look", "Cue marks" }; int ok = 1;
    t_view = 1; shut(); g_at = 0; int p0 = t_parts; CHECK(mark(0) == 1 && (look(), L.n == 6), "Q47 TRACK MARK opens the line: six settings, no zoom, for the knob does that");
    for (int i = 0; i < 6 && i < L.n; i++) ok &= row_is(i, ROW[i]);
    CHECK(ok && !L.at, "Q48 phase meter, waveform, sections, layout, deck look, cue marks, in that order, on the first");
    for (int i = 1; i <= 6; i++) { push(0); look(); ok &= L.at == i % 6; } CHECK(ok && t_parts == p0, "Q48b a push: the next setting, after the last the first again, and nothing is changed by that");
    if (strcmp(L.row[0].value, "SLIDE")) printf("     it says \"%s\", kind %d\n", L.row[0].value, L.row[0].kind);
    CHECK(!strcmp(L.row[0].value, "SLIDE"), "Q49 the phase meter slides unless something else was chosen");
    beat(1); look(); int off = !strcmp(L.row[0].value, "OFF"); beat(1); look(); int step = !strcmp(L.row[0].value, "STEP"); beat(1); look(); CHECK(off && step && !strcmp(L.row[0].value, "SLIDE"), "Q50 BEAT >: OFF, STEP, SLIDE");
    CHECK(mark(0) == 1 && (look(), !L.n) && !turn(1), "Q51 TRACK MARK again closes it, and the knob zooms again");
    CHECK(mark(1) == 0 && (look(), !L.n), "Q52 SHIFT + TRACK MARK is the player's");
    CHECK(!strcmp(cdjv_quick_hint(), "TRACK MARK: settings"), "Q52b the view's first line names the key");
    mark(0); look(); CHECK(mark(1) == 0 && (look(), L.n), "Q53 also while the line is open, which stays"); later(600000); look(); CHECK(L.n, "Q54 it does not go by itself"); mark(0); look(); CHECK(!L.n, "Q54b the key that opened it closes it, ten minutes later too");
    for (int l = 0; l < 4; l++) { static const char *const N[] = { "stacked", "double", "single", "vertical" }; xrr_cfg_set("cdjview_layout", N[l]); mark(0); look(); ok &= L.n == 6; shut(); } CHECK(ok, "Q55 the same six in every layout");
    for (int i = 0; i < 2; i++) { xrr_cfg_set("cdjview_look", i ? "classic" : "waveforms"); mark(0); look(); ok &= L.n == 6 && !strcmp(L.row[4].value, i ? "CLASSIC" : "WAVEFORMS"); shut(); } xrr_cfg_set("cdjview_look", "waveforms");
    CHECK(ok, "Q55b with CLASSIC too");
    t_view = 0; t_says[0] = 0; CHECK(mark(0) == 1 && t_says[0] && (look(), !L.n), "Q56 on the player's screen the key alone does not split a recording either: it says how"); CHECK(mark(1) == 0, "Q57 with SHIFT it does"); t_view = 1;
    t_line = 1; t_says[0] = 0; CHECK(mark(0) == 1 && t_says[0] && (look(), !L.n), "Q58 another mod's line has the knob: it says so"); t_line = 0;
    t_rule = 0; CHECK(mark(0) == 0 && (look(), !L.n) && mark(1) == 1 && (look(), L.n == 6), "Q59 the other way round when the DJ wants the keys stock"); shut(); t_view = 0; CHECK(mark(0) == 0 && mark(1) == 0, "Q60 then outside of our views both are the player's"); t_view = 1; t_rule = 1;
    int down = key(RRP_KEY_TRACKMARK, RRP_OP_DOWN, 0, 0); t_view = 0; int up = key(RRP_KEY_TRACKMARK, RRP_OP_UP, 1, 0); t_view = 1; CHECK(down && up, "Q61 a press that was kept is kept until it is let go"); shut();
}
static int tracks_now(void) { return xrr_cfg_on("vj_decks", 0) ? 2 : xrr_cfg_on("vj_tracks", 1); }
static void tracks_set(int k) { xrr_cfg_set("vj_decks", k == 2 ? "on" : "off"); xrr_cfg_set("vj_tracks", k ? "on" : "off"); }
static void test_dj(void)                  /* VJ View: the same knob and TRACK MARK, for the tracks under the picture */
{
    t_view = 2; shut(); tracks_set(1); int lay = layout(), p = t_parts, o = t_opened; t_says[0] = 0;
    CHECK(push(0) == 1 && (look(), L.n > 0) && row_is(L.at, "Tracks") && tracks_now() == 1 && t_parts == p, "Q69 VJ View, a push: the settings, on Tracks, and nothing changes");
    CHECK(turn(1) == 1 && (look(), tracks_now() == 2) && layout() == lay, "Q70 TURN: both decks"); turn(-1); turn(-1); look(); CHECK(!tracks_now(), "Q71 and back, to the picture alone"); shut();
    t_line = 1; CHECK(push(0) == 1 && (look(), tracks_now() == 2) && !L.n && !strcmp(t_says, "FULL SIZE"), "Q71b while TURN is another mod's the push alone takes the next one and says so"); t_line = 0; tracks_set(1); look();
    key(RRP_KEY_KNOB, RRP_OP_DOWN, 0, 0); later(900); look(); key(RRP_KEY_KNOB, RRP_OP_UP, 0, 0); look(); CHECK(t_opened == o + 1 && tracks_now() == 1, "Q72 held: GRID ADJUST, as in CDJ View");
    tracks_set(2); key(RRP_KEY_KNOB, RRP_OP_DOWN, 0, 0); later(900); look(); key(RRP_KEY_KNOB, RRP_OP_UP, 0, 0); look(); CHECK(t_opened == o + 2 && tracks_now() == 2, "Q73 with FULL too, and it stays chosen");
    push(1); look(); int row = -1, rows = 0; for (int i = 0; i < L.n; i++) if (row_is(i, "Tracks")) { row = i; rows++; } CHECK(rows == 1 && L.row[row].kind == CDJV_Q_VALUE && !strcmp(L.row[row].value, "FULL"), "Q74 its settings have it too, as one row"); shut();
    CHECK(push(1) == 1 && (look(), L.n > 0) && tracks_now() == 2, "Q75 SHIFT + PUSH opens them and changes nothing"); shut();
    t_under_on = 1; look(); CHECK(t_under && t_under->up() == 1, "Q82 the tracks are known to TRACK MARK (panel.h)");
    CHECK(mark(0) == 1 && (look(), tracks_now() == 1) && !strcmp(t_says, "MINI SIZE") && !L.n, "Q83 TRACK MARK: MINI, it says so, and no settings line comes with it");
    CHECK(mark(0) == 1 && (look(), tracks_now() == 0) && !strcmp(t_says, "NO TRACKS"), "Q84 again: the picture alone"); CHECK(mark(0) == 1 && (look(), tracks_now() == 2), "Q84b and again: FULL"); p = t_parts; mark(0); mark(0); mark(0); look(); CHECK(tracks_now() == 2 && t_parts == p, "Q85 three quick presses, before anybody looked: as it was");
    mark(0); mark(0); look(); CHECK(tracks_now() == 0, "Q86 two: two steps"); push(1); look(); mark(0); look(); CHECK(!L.n && tracks_now() == 2, "Q87 with the settings line open: the next one, and the line goes");
    t_view = 0; int gone = t_under->up(); t_view = 1; int cdj = t_under->up(); t_view = 2; CHECK(gone == -1 && cdj == -1 && t_under->up() == 1 && tracks_now() == 2, "Q88 the stock screen, the list or CDJ View in front: not theirs, and back in VJ View it is as before");
    xrr_cfg_set("vj_tracks", "off"); CHECK(set_now(named("vj_tracks")) == 2, "Q88b both decks count as FULL also where ExtendRR.txt has the waveforms off");
    t_view = 1; CHECK(mark(0) == 1 && (look(), L.n == 6), "Q89 in CDJ View TRACK MARK is the settings line as before"); shut(); t_under_on = 0; tracks_set(1); t_view = 1; t_opened = 0;
}
static void test_beat(void)                /* BEAT < and > while the line is there: the value before, the next one */
{
    static const unsigned B[2] = { RRP_KEY_BEATPREV, RRP_KEY_BEATNEXT }; int ok = 1;
    t_view = 1; shut(); CHECK(!press(B[0], 0) && !press(B[1], 0), "Q62 no line: BEAT < and > are the player's");
    g_at = 0; xrr_cfg_set("cdjview_meter", "slide"); mark(0); look(); static const char *const UP[] = { "OFF", "STEP", "SLIDE" };
    for (int i = 0; i < 3; i++) { ok &= press(B[1], 0) == 1; look(); ok &= !strcmp(L.row[0].value, UP[i]) && L.at == 0; } for (int i = 1; i >= -1; i--) { ok &= press(B[0], 0) == 1; look(); ok &= !strcmp(L.row[0].value, UP[(i + 3) % 3]); }
    CHECK(ok, "Q63 BEAT > the next value, BEAT < the one before, kept from the player");
    xrr_cfg_set("cdjview_meter", "slide"); xrr_cfg_set("cdjview_layout", "stacked"); for (int i = 0; i < 3; i++) push(0); press(B[1], 0); look(); CHECK(L.at == 3 && !strcmp(L.row[3].value, "DOUBLE"), "Q64 of the setting that PUSH chose");
    later(60000); press(B[0], 0); look(); CHECK(L.n == 6 && !strcmp(L.row[3].value, "STACKED"), "Q65 a minute later BEAT < is still the line's"); xrr_cfg_set("cdjview_layout", "stacked");
    CHECK(!press(B[1], 1), "Q66 SHIFT + BEAT is the player's"); look();
    xrr_cfg_set("club_lock", "locked"); t_says[0] = 0; char was[24]; snprintf(was, sizeof was, "%s", L.row[3].value); press(B[1], 0); look();
    CHECK(L.at == 3 && strcmp(L.row[3].value, was) && !t_says[0], "Q66b the settings are locked: the layout stays free");
    push(0); push(0); push(0); look(); snprintf(was, sizeof was, "%s", L.row[0].value); press(B[1], 0); look();
    CHECK(L.at == 0 && !strcmp(L.row[0].value, was) && t_says[0], "Q66c the phase meter stays as it is, and the reason is said"); xrr_cfg_set("cdjview_layout", "stacked"); xrr_cfg_set("club_lock", "open");
    key(B[0], RRP_OP_DOWN, 0, 0); int both = key(B[1], RRP_OP_DOWN, 0, 0); shut(); CHECK(both == 1 && key(B[0], RRP_OP_UP, 0, 0) == 1 && key(B[1], RRP_OP_UP, 0, 0) == 1, "Q67 what was kept is kept until it is let go, both too, though the line is gone");
    key(B[0], RRP_OP_DOWN, 0, 0); mark(0); look(); CHECK(!key(B[0], RRP_OP_UP, 0, 0), "Q68 and one that began as the player's stays the player's"); shut(); xrr_cfg_set("cdjview_zoom", "normal");
}
static int said_row;
static void test_turn(void)                /* TURN: the value, as in the menu and the groovebox */
{
    int ok = 1; t_view = 1; shut(); g_at = 0; xrr_cfg_set("cdjview_meter", "off"); mark(0); look(); static const char *const UP[] = { "STEP", "SLIDE", "SLIDE", "STEP", "OFF", "OFF" }; static const int BY[] = { 1, 20, 1, -10, -1, -1 };
    for (int i = 0; i < 6; i++) { int p = t_parts; ok &= turn(BY[i]) == 1; look(); ok &= !strcmp(L.row[0].value, UP[i]) && L.at == 0 && t_parts == p + (i != 2 && i != 5); }
    CHECK(ok, "Q90 TURN: the next value, the one before, one a click however fast, and it stops at the ends; the picture follows");
    push(0); look(); int at = L.at; push(1); look(); CHECK(at == 1 && L.at == 0, "Q91 PUSH: the next setting, SHIFT + PUSH the one before");
    t_auto = 1; CHECK(!turn(1) && (look(), !strcmp(L.row[0].value, "OFF")), "Q92 Automix's window has the knob before it"); t_auto = 0; xrr_cfg_set("cdjview_meter", "slide"); shut(); CHECK(!turn(1), "Q93 closed: the knob zooms again");
    t_view = 2; push(1); look(); ok = turn(1) == 1; look(); shut(); CHECK(ok && !turn(1), "Q94 in VJ View too: while the settings are there TURN is theirs, no other picture comes"); t_view = 1;
}
static void test_rows(int view)
{
    int page = view == 1 ? PG_CDJ : PG_VJ, want = 0, seen = 0, ok = 1, same = 1, parts = 1;
    if (view == 1) return;                 /* its six: test_mark */
    t_view = view; push(1); look(); for (int i = 0; i < 20 && L.at; i++) { push(0); look(); }
    for (int i = 0; i < set_count(); i++) want += set_on_page(i, page) && !set_at(i)->menu_only ;
    for (int i = 0; i < set_count(); i++) {
        if (!set_on_page(i, page) || set_at(i)->menu_only ) continue;
        ok &= L.at == seen && row_is(L.at, set_name(i));
        int was = set_now(i), n = set_choices(i);
        for (int k = 1; k <= n; k++) {
            char t[24], up[15]; int p = t_parts; beat(1); look(); set_text(i, -1, t, sizeof t); capitals(up, sizeof up, t);
            same &= set_now(i) == (was + k) % n && L.at == seen;
            same &= L.row[L.at].kind == CDJV_Q_VALUE ? !strcmp(L.row[L.at].value, up) : L.row[L.at].kind == (set_now(i) ? CDJV_Q_ON : CDJV_Q_OFF);
            if (!same && !said_row++) printf("     %s: setting %d of %d (was %d, push %d), the line says \"%s\", kind %d, wanted \"%s\"\n", SET[i].key, set_now(i), n, was, k, L.row[L.at].value, L.row[L.at].kind, up);
            parts &= t_parts == p + 1;
        }
        seen++; if (seen < want) { push(0); look(); }
    }
    CHECK(L.n == want && seen == want && ok, "Q11 the rows are the page's, in its order, without those for the menu only");
    CHECK(L.at == want - 1 && (push(0), look(), L.at == 0) && (push(1), look(), L.at == want - 1), "Q12 PUSH on the last one: the first again, and SHIFT + PUSH goes back");
    CHECK(same, "Q13 BEAT > takes the next value, the last one is followed by the first, and the line says so");
    CHECK(parts, "Q14 the picture follows every change at once");
    int at = L.at; shut(); push(1); look(); CHECK(L.at == at, "Q15 opened again: where it was"); shut();
}
static void test_time(void)
{
    t_view = 1; push(1); look(); later(600000); CHECK((look(), L.n > 0) && turn(1) && (look(), L.n > 0), "Q16 it has no clock: open until a key closes it, and the knob is its own all the while");
    push(1); look(); CHECK(L.n > 0, "Q17 SHIFT + push while it is open: the setting before, and it stays"); shut(); CHECK(!L.n && !turn(1), "Q18 BACK closes it");
    push(1); look(); t_menu = 1; cdjv_quick_get(&L); t_menu = 0; CHECK(!L.n && !xrr_cdjview_quick_open(), "Q19 the MODS menu closes it for good");
    push(1); look(); t_view = 0; cdjv_quick_get(&L); t_view = 1; CHECK(!L.n && !xrr_cdjview_quick_open(), "Q20 so does all that takes the view away");
    push(1); look(); t_box = 1; CHECK(push(0) == 0 && push(1) == 0 && !turn(1) && (look(), !L.n), "Q20b a mod's box comes up: the line closes, and the knob is the box's"); t_box = 0; look(); CHECK(!L.n, "Q20c and stays closed");
    int down = key(RRP_KEY_KNOB, RRP_OP_DOWN, 0, 0); t_menu = 1; int up = key(RRP_KEY_KNOB, RRP_OP_UP, 0, 0); t_menu = 0;
    CHECK(down && up, "Q21 a press that was kept is kept until it is let go");
    push(1); look(); push(0); shut(); int p = t_parts, at; push(1); look(); at = L.at; CHECK(t_parts == p && at == L.at, "Q22 nothing is left over from the last time"); shut();
    set_apply(0, 0); push(1); look(); int lay = -1; for (int i = 0; i < L.n; i++) if (row_is(i, "Layout")) lay = i;
    xrr_cfg_set("cdjview_layout", "vertical"); later(AGAIN_MS); look(); CHECK(lay >= 0 && !strcmp(L.row[lay].value, "VERTICAL"), "Q23 a value changed elsewhere is there within 250 ms"); shut(); xrr_cfg_set("cdjview_layout", "stacked");
}

static int find(const char *label) { for (int i = 0; i < set_count(); i++) if (!strcmp(set_at(i)->label, label)) return i; return -1; }
static void send(const char *label) { put(&t_menu, 1); xrr_cdjview_quick_show(find(label)); look(); put(&t_menu, 0); look(); }
static void test_sent(void)                /* a choice in the menu that only the view can show */
{
    shut(); t_view = 0; send("Zoom"); CHECK(!L.n, "Q25 the menu sent a row here: nothing before the view is up");
    later(300); t_view = 1; look(); CHECK(L.n && row_is(L.at, "Zoom"), "Q26 then the line is open, on that row");
    char was[15]; memcpy(was, L.row[L.at].value, 15); beat(1); look(); CHECK(row_is(L.at, "Zoom") && strcmp(was, L.row[L.at].value), "Q27 and BEAT > goes on from there"); shut(); CHECK(!L.n, "Q28 BACK closes it as always");
    send("Picture"); CHECK(!L.n, "Q29 the other view still shows: not in that"); t_view = 2; look(); CHECK(L.n && row_is(L.at, "Picture"), "Q30 in its own"); shut(); t_view = 1;
    send("On air"); CHECK(L.n && row_is(L.at, "Fader, ON AIR"), "Q31 also a row that the line does not have by itself"); int k = L.row[L.at].kind; beat(1); look(); CHECK(row_is(L.at, "Fader, ON AIR") && L.row[L.at].kind != k, "Q32 to see it both ways"); shut();
    push(1); look(); int air = 0; for (int i = 0; i < L.n; i++) air |= row_is(i, "Fader, ON AIR"); CHECK(L.n && !air, "Q33 opened by hand: without it"); shut();
    t_view = 0; send("Zoom"); later(SENT_MS + 100); look(); t_view = 1; look(); CHECK(!L.n, "Q34 the view did not come within 2 s: no line by surprise later");
}

static int t_stop, t_torn; static unsigned t_seen;
static void *menu_thread(void *a) { (void)a; while (!get(&t_stop)) { xrr_cdjview_quick_tick(xrr_now_ms()); usleep(200); } return NULL; }
static void *view_thread(void *a)
{
    static struct cdjv_quick q; (void)a;
    while (!get(&t_stop)) {
        cdjv_quick_get(&q);
        if (!q.n) continue;
        t_seen++;
        if (q.n > CDJV_QUICK || q.at >= q.n) put(&t_torn, 1);
        for (int i = 0; i < q.n && i < CDJV_QUICK; i++) if (!q.row[i].label[0] || (q.row[i].kind == CDJV_Q_VALUE) != (q.row[i].value[0] != 0)) put(&t_torn, 2);
    }
    return NULL;
}
static void test_threads(void)
{
    pthread_t m, v; put(&t_view, 1);
    pthread_create(&m, NULL, menu_thread, NULL); pthread_create(&v, NULL, view_thread, NULL);
    for (int i = 0; i < 6000; i++) { if (i % 40 == 0) press(RRP_KEY_BACK, 0); else if (i % 3) beat(i % 7 < 4 ? 1 : -1); else push(i & 1); if (i % 500 == 0) put(&t_view, i % 1000 ? 1 : 2); usleep(100); }
    put(&t_stop, 1); pthread_join(m, NULL); pthread_join(v, NULL);
    CHECK(!t_torn && t_seen > 100, "Q24 keys, menu and view at once: never half a line");
}
int main(void)
{
    test_open(); test_mark(); test_beat(); test_turn(); test_dj(); test_push(); test_rows(2); test_time(); test_sent(); test_threads();
    RESULT();
}
