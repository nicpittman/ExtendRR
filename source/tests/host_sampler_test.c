/* host_sampler_test.c -- ExtendRR: the sampler on the screen (src/mods/samples/smp_panel.c) and the thin line it becomes (smp_sign.c):
 * when it is there, where, what it covers, which keys it takes, what it draws. With platform/panels.c in the tree TRACK MARK is in it too.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in is a sample pad whose pads, sounds and names the test sets, and a screen that remembers what it was given.
 */
#define HOST_U32
#include "host.h"
#include "../src/mods/samples/smp_sign.c"
#define g_px g_px_panel
#define draw draw_panel
#define TOP PANEL_TOP                          /* both files have names of their own */
#include "../src/mods/samples/smp_panel.c"
#undef g_px
#undef draw
#undef TOP
#if __has_include("../src/platform/panels.c")
#include "../src/platform/panels.c"
#undef listen
#define PANELS 1
#else
#define PANELS 0
#endif
#include "../src/platform/decks.h"
#include "../src/platform/input.h"

static int t_pads[2], t_beatless[2], t_mode[SMP_PADS], t_menu, t_box, t_line, t_view, t_layout, t_play = 1, t_lists, t_plays[2], t_says; static unsigned t_now;
struct smp_pad smp_pad[SMP_PADS];
const char *const SMP_MODE_NAME[SMP_MODES] = { "one shot", "hold", "beat" }, *const SMP_KEY_NAME[SMP_KEYS] = { "hot cue", "slip loop", "beat jump" };
static int T(int *p) { return __atomic_load_n(p, __ATOMIC_RELAXED); }
int xrr_samples_pads(int d) { return T(&t_pads[d]); }
int smp_mode(int p) { return t_mode[p]; }
int smp_key(void) { return SMP_KEY_HOTCUE; }
unsigned smp_sounding(void) { return __atomic_load_n(&t_now, __ATOMIC_RELAXED); }
int smp_no_beat(int d) { return T(&t_beatless[d]); }
int xrr_page_open(void) { return T(&t_menu); }
int xrr_box_up(void) { return T(&t_box); }
static int t_quick; int xrr_cdjview_quick_back(void) { return T(&t_quick); }
int xrr_knob_taken(void) { return T(&t_box) || T(&t_line); }
int xrr_said(char *t, size_t n) { if (!T(&t_says)) return -1; snprintf(t, n, "330 MS"); return 0; }
int xrr_cdjview_shows_any(void) { return T(&t_view); }
int xrr_cdjview_info(int *mode) { *mode = T(&t_layout); return 1; }
int rrp_stock_play_screen(void) { return T(&t_play); }
const char *rrp_stock_elsewhere(void) { return T(&t_lists) ? "the list" : NULL; }
static rrp_view t_shown; int rrp_fb1_show(const rrp_view *v) { t_shown = *v; return 0; }
int rrp_deck_transport(int d, struct rrp_transport *t, uint32_t *seen) { *seen = 0; memset(t, 0, sizeof *t); t->playing = T(&t_plays[d]); return 0; }
int rrp_deck_mix(int d, struct rrp_mix *m) { (void)d; memset(m, 0, sizeof *m); return 0; }
int xrr_mods_on(void) { return 1; }
int rrp_stock_records(void) { return 0; }
static unsigned t_press; unsigned xrr_key_count(void) { return t_press; }
static xrr_onkey_fn t_fn; int xrr_onkey_install(void) { return 0; } int xrr_onkey_claim(xrr_onkey_fn f) { t_fn = f; return 0; }
static int mark_down(void) { t_press++; int k = t_fn ? t_fn(RRP_KEY_TRACKMARK, 0, RRP_OP_DOWN, NULL) : 0; if (t_fn) t_fn(RRP_KEY_TRACKMARK, 0, RRP_OP_UP, NULL); return k; }

static void sounds(int st) { static const char *const N[] = { "Air horn", "Siren", "Clap", "Rewind", "Kick", "A name that is much to", "Bell", "" }; for (int p = 0; p < SMP_PADS; p++) { snprintf(smp_pad[p].name, SMP_NAME, "%s", N[p]); smp_pad[p].ms = 1400u + 700u * (unsigned)p; smp_pad[p].why = "Not enough memory"; smp_pad[p].st = st < 0 ? p % 4 : st; } }
static void pad(int a, int b) { __atomic_store_n(&t_pads[0], a, __ATOMIC_RELAXED); __atomic_store_n(&t_pads[1], b, __ATOMIC_RELAXED); }
static int count(const rrp_view *v, uint16_t c) { int n = 0; for (int i = 0; i < v->w * v->h; i++) n += v->px[i] == c; return n; }
/* its picture, with a wall behind the memory it may use */
static int paints(const rrp_view *v)
{
    int cap = (int)(sizeof g_px_panel / sizeof *g_px_panel); if (!v || v->w * v->h > cap) return 0;
    for (int i = 0; i < cap; i++) g_px_panel[i] = 0x1234;
    v->render();
    int out = 0; for (int i = v->w * v->h; i < cap; i++) out += g_px_panel[i] != 0x1234;
    return !out && !count(v, 0x1234) && count(v, UI_WHITE) + count(v, UI_BLACK) > 1000 && v->x >= 1 && v->x + v->w <= 799 && v->y >= 0 && v->y + v->h <= 480 && v->w < 800;
}
static int t_stop;
static void *keys(void *a) { (void)a; unsigned r = 5; while (!T(&t_stop)) { r = r * 1103515245u + 12345u; switch (r >> 16 & 7) { case 0: pad(1, 0); break; case 1: pad(1, 1); break; case 2: pad(0, 0); break; case 3: smp_panel_back(); break; case 4: PANEL.show(); break; case 5: PANEL.hide(); break; case 6: __atomic_store_n(&t_now, r >> 8 & 0xffff, __ATOMIC_RELAXED); break; default: mark_down(); } usleep(50); } return NULL; }

int main(void)
{
    static const int MODES[] = { 1, 2, 3, 4, 5 }; const rrp_view *v; char say[80]; int ok;
    sounds(SMP_GOOD); smp_panel_in();
    CHECK(!xrr_samples_sign() && PANEL.up() == -1 && !smp_panel_back() && !xrr_samples_turn(), "SP1 no pads are samples: nothing on the screen, no key of it");
    /* it comes with the pads, and goes with them */
    smp_panel_opens(0); pad(1, 0); v = xrr_samples_sign();
    CHECK(xrr_samples_turn() == 2 && smp_panel_is(v) && PANEL.up() == 1 && v->w == DOCK_W && v->h == DOCK_H && v->y == DOCK_Y && !(v->w % 8) && xrr_samples_docks() && paints(v), "SP2 HOT CUE held: the panel, with all eight, and it wants both decks above it");
    CHECK(xrr_samples_turn() == 1 && !xrr_samples_turn() && !xrr_samples_turn(), "SP3 nothing new: it is not drawn again"); later(3600000); CHECK(!xrr_samples_turn() && smp_panel_is(xrr_samples_sign()), "SP4 an hour later it is still there");
    int still = count(v, UI_GREEN), amber = count(v, UI_AMBER), light = count(v, DOCK_REST);
    t_now = 1; ok = xrr_samples_turn() == 1; v->render(); int one = count(v, UI_GREEN); t_now = 1 | 16; v->render(); int two = count(v, UI_GREEN); CHECK(ok && !still && one > 4000 && two > 1.8 * one, "SP5 a pad that sounds is lit, and only that one");
    t_now = (unsigned)SMP_WAITS(2); v->render(); CHECK(!amber && count(v, UI_AMBER) > 300 && !count(v, UI_GREEN), "SP6 one that waits for the beat has a frame"); t_now = 0;
    int y = v->y; t_plays[0] = 1; smp_panel_opens(1); pad(1, 1); v = xrr_samples_sign(); CHECK(smp_panel_is(v) && v->y == y, "SP7 deck 2 as well, and a deck starts: it does not jump"); t_plays[0] = 0; v->render(); CHECK(count(v, DOCK_REST) > 1.8 * light && light > 5000, "SP8 the pads of a deck whose pads are samples stand out, the other one is not");
    pad(0, 0); CHECK(xrr_samples_turn() == 2 && !xrr_samples_sign() && PANEL.up() == -1, "SP9 the pads are the player's again: nothing is left");
    /* every place, every state of the sounds */
    for (int st = -1; st <= SMP_BAD; st++) {
        sounds(st); ok = 1;
        for (int view = 0; view < 6; view++) for (int who = 1; who < 4; who++) for (int pl = 0; pl < 4; pl++) {
            t_view = view > 0; t_layout = view ? MODES[view - 1] : 0; pad(0, 0); t_plays[0] = pl & 1; t_plays[1] = pl >> 1; smp_panel_opens(who == 2); pad(who & 1, who >> 1); t_now = (unsigned)(who * 0x0305); t_beatless[0] = pl & 1; t_says = pl == 3;
            v = xrr_samples_sign(); ok &= paints(v) && v->y == DOCK_Y;
        }
        snprintf(say, sizeof say, "SP10 %s: drawn in its picture in all six views, under both decks", st < 0 ? "some of each" : st == SMP_NONE ? "no file" : st == SMP_NAMED ? "not read yet" : st == SMP_GOOD ? "all good" : "none can be played"); CHECK(ok, say);
    }
    sounds(SMP_GOOD); t_view = t_layout = t_says = 0; t_plays[0] = t_plays[1] = t_beatless[0] = 0; t_now = 0; pad(1, 0);
    /* the keys */
    xrr_samples_turn(); CHECK(xrr_samples_back() && smp_panel_back() == 1 && xrr_samples_back() && PANEL.up() == 0 && xrr_samples_turn() == 2, "SP11 BACK: the thin line"); CHECK(!xrr_samples_docks(), "SP11b and the view has the whole screen again");
    v = xrr_samples_sign(); CHECK(v == &g_sign && v->w == 400 && v->h == 40 && v->y == 302 && xrr_samples_pads(0), "SP12 it is the sign as before, and the pads stay samples");
    v->render(); CHECK(!PANELS || (smp_panel_says() && !strcmp(smp_panel_says(), "TRACK MARK: show")), "SP13 for a moment it says how to get the panel back"); later(5000); CHECK(!smp_panel_says(), "SP14 then the sounds again");
    CHECK(!smp_panel_back() && !xrr_samples_back(), "SP15 BACK again is not for it, and CDJ View may say its words"); pad(0, 0); pad(1, 0); CHECK(!smp_panel_is(xrr_samples_sign()), "SP16 made small it stays small the next time");
    if (PANELS) {
        CHECK(mark_down() == 1 && PANEL.up() == 1 && smp_panel_is(xrr_samples_sign()), "SP17 TRACK MARK: there again"); CHECK(mark_down() == 1 && PANEL.up() == 0, "SP18 and once more: hidden, one press, one step");
        pad(0, 0); CHECK(mark_down() == 0, "SP19 no pads are samples: TRACK MARK is not ours"); pad(1, 0);
    }
    PANEL.show(); CHECK(PANEL.up() == 1, "SP20 shown");
    t_menu = 1; CHECK(!smp_panel_back(), "SP21 the menu is open: BACK is the menu's"); t_menu = 0; t_line = 1; CHECK(!smp_panel_back() && PANEL.up() == 1, "SP22 a line of settings is up: BACK is that one's"); t_line = 0;
    t_quick = 1; CHECK(!smp_panel_back() && !xrr_samples_back() && PANEL.up() == 1, "SP22b CDJ View's own line is open or was just closed: that was the one step"); t_quick = 0;
    t_box = 1; CHECK(PANEL.up() == 0 && !xrr_samples_docks() && !smp_panel_back(), "SP23 another box of ours lies there: BACK is that one's"); t_box = 0; CHECK(PANEL.up() == 1, "SP24 it goes, and the panel is there again");
    /* the stock song list, and what else has the plane */
    t_lists = 1; CHECK(!smp_panel_is(v = xrr_samples_sign()) && v->h == LINE_H && v->y == 458 && !smp_panel_back(), "SP25 the stock song list: only the thin line, and BACK is the list's"); t_lists = 0; t_play = 0; CHECK(!smp_panel_is(xrr_samples_sign()), "SP26 another stock page: the same"); t_play = 1;
    { static uint16_t box[400 * 316]; rrp_view m = { 400, 316, 200, 0, 235, box, NULL, "menu", 0 }; xrr_samples_show(&m); CHECK(t_shown.h == 316 + LINE_H && t_shown.w == 400, "SP27 the menu: with the thin line at its edge"); v = xrr_samples_sign(); xrr_samples_show(v); CHECK(t_shown.h == DOCK_H && t_shown.w == DOCK_W, "SP28 the panel itself has no line"); }
    /* both threads */
    { pthread_t t; long end = h_now() + 1500; pthread_create(&t, NULL, keys, NULL); int bad = 0; while (h_now() < end) { xrr_samples_turn(); v = xrr_samples_sign(); if (v) { if (v->x < 0 || v->y + v->h > 480) bad++; v->render(); } } __atomic_store_n(&t_stop, 1, __ATOMIC_RELAXED); pthread_join(t, NULL); CHECK(!bad, "SP29 keys and drawing at once"); }
    printf("     with platform/panels.c: %s\n", PANELS ? "yes" : "no");
    RESULT();
}
