/* host_panel_test.c -- platform/panels.c and mods/menu/callkeys.c: on which side a panel of ours is, TRACK MARK, and CUE/LOOP CALL.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The stand-in is two decks (playing, fader, in a loop) and panels that remember what they were told.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/platform/panels.c"
#include "../src/mods/menu/callkeys.c"

static int fails, checks;
#define CHECK(c, name) do { int ok_ = (c); checks++; if (!ok_) fails++; printf("%s %s\n", ok_ ? "PASS" : "FAIL", name); } while (0)

static struct { int plays, fader, loop, unread; } D[2];
static int t_mods = 1, t_computer, t_rule = 1;
static const char *t_call, *t_fx = "on", *t_groove = "on";
int rrp_deck_transport(int d, struct rrp_transport *o, uint32_t *seen) { (void)seen; memset(o, 0, sizeof *o); o->playing = D[d].plays; return D[d].unread; }
int rrp_deck_mix(int d, struct rrp_mix *o) { memset(o, 0, sizeof *o); o->level = (uint16_t)D[d].fader; return D[d].unread; }
int rrp_deck_status(int d, struct rrp_status *o) { memset(o, 0, sizeof *o); o->looping = (uint8_t)D[d].loop; return D[d].unread; }
int rrp_computer_mode(void) { return t_computer; }
int xrr_mods_on(void) { return t_mods; }
int xrr_screen_keys(void) { return t_rule; }
static int t_records, t_open; static unsigned t_press; static xrr_onkey_fn t_key;
int rrp_stock_records(void) { return t_records; }
int xrr_page_open(void) { return t_open; }
unsigned xrr_key_count(void) { return t_press; }
int xrr_onkey_install(void) { return 0; }
int xrr_onkey_claim(xrr_onkey_fn f) { t_key = f; return 0; }
static int again(void) { t_press++; return xrr_panel_mark(); }      /* a new press, and CDJ View asks */
static int press(unsigned id, int ch, int up_too) { t_press++; int k = t_key(id, (unsigned)ch, RRP_OP_DOWN, NULL); if (up_too && t_key(id, (unsigned)ch, RRP_OP_UP, NULL) != k) k = -1; return k; }
void xrr_log(const char *f, ...) { (void)f; }
int xrr_cfg(const char *k, char *v, size_t n)
{
    const char *s = !strcmp(k, "call_keys") ? t_call : !strcmp(k, "fx_page") ? t_fx : !strcmp(k, "groove") ? t_groove : NULL;
    if (!s) return 0;
    snprintf(v, n, "%s", s); return 1;
}
int xrr_cfg_on(const char *k, int def) { char v[16]; return xrr_cfg(k, v, sizeof v) ? !strcmp(v, "on") : def; }

static int A, B, G, showed, hidden;              /* up() of the FX page, the Auto window, the Groovebox */
#define PANEL(p, NAME) static int up_##p(void) { return p; } static void hide_##p(void) { hidden++; p = 0; } static void show_##p(void) { showed++; p = 1; } \
    static const struct xrr_panel P_##p = { NAME, up_##p, hide_##p, show_##p };
static int V; PANEL(V, "decks") PANEL(A, XRR_PANEL_FX) PANEL(B, "Auto window") PANEL(G, XRR_PANEL_GROOVE)
static void decks(int p0, int f0, int p1, int f1) { D[0].plays = p0; D[0].fader = f0; D[1].plays = p1; D[1].fader = f1; }
static void away(void) { A = B = G = -1; showed = hidden = 0; xrr_panel_from(-1); }
static int key(unsigned id, int deck, int shift) { int k = callkeys_key(id, (unsigned)deck + 1, RRP_OP_DOWN, shift); if (callkeys_key(id, (unsigned)deck + 1, RRP_OP_UP, shift) != k) printf("FAIL half a press\n"), fails++; return k; }

int main(void)
{
    const unsigned L = RRP_KEY_CALLPREV, R = RRP_KEY_CALLNEXT;
    A = B = G = -1; callkeys_follow();
    CHECK(!again() && xrr_panel_any() == -1 && !key(L, 0, 1) && !key(R, 1, 1), "P1 no panels in this build: TRACK MARK is Player settings, CUE/LOOP CALL is stock");
    static const struct xrr_panel no = { "x", up_A, hide_A, NULL };
    CHECK(!xrr_panel_add(&P_A) && !xrr_panel_add(&P_A) && !xrr_panel_add(&P_B) && !xrr_panel_add(&P_G) && xrr_panel_add(&no) == -1 && xrr_panel_add(NULL) == -1 && g_n == 3, "P2 three panels, each once, and none without show");

    away(); decks(1, 256, 0, 256); int a = xrr_panel_side(); decks(0, 256, 1, 256); int b = xrr_panel_side();
    CHECK(a == 1 && b == 0, "S1 one deck plays: over the other one");
    decks(1, 256, 1, 0); xrr_panel_from(0); a = xrr_panel_side(); xrr_panel_from(1); b = xrr_panel_side(); CHECK(a == 0 && b == 1, "S2 both play: the deck whose key it was");
    decks(1, 0, 1, 256); xrr_panel_from(-1); a = xrr_panel_side(); decks(0, 256, 0, 100); b = xrr_panel_side(); CHECK(a == 0 && b == 1, "S3 no deck's key: the lower fader, playing or not");
    decks(0, 256, 0, 256); a = xrr_panel_side(); decks(0, 252, 0, 256); CHECK(a == 1 && xrr_panel_side() == 1, "S4 level: below");
    decks(1, 256, 0, 256); a = xrr_panel_side(); A = 1; decks(1, 0, 1, 256); b = xrr_panel_side(); decks(0, 0, 1, 256); CHECK(a == 1 && b == 1 && xrr_panel_side() == 1, "S5 it stays where it is while it is up, whatever the decks do");
    A = 0; CHECK(xrr_panel_side() == 0, "S6 hidden and asked again: as the decks are now");
    D[0].unread = D[1].unread = 1; away(); CHECK(xrr_panel_side() == 1, "S7 nothing can be read: below"); D[0].unread = D[1].unread = 0;

    away(); G = 1; CHECK(xrr_panel_any() == 1 && again() && G == 0 && hidden == 1 && xrr_panel_any() == 0, "M1 TRACK MARK hides it, and it goes on");
    CHECK(again() && G == 1 && showed == 1, "M2 again: there it is");
    A = 1; xrr_panel_side(); CHECK(again() && A == 0 && G == 1, "M3 two are up: the one opened last goes");
    CHECK(again() && G == 0 && again() && G == 1 && A == 0, "M4 then the other; none up: the one hidden last comes");
    away(); CHECK(!again() && !showed && !hidden, "M5 none runs: Player settings");
    A = 1; xrr_panel_any(); A = -1; B = 0; CHECK(again() && B == 1 && A == -1, "M6 one was closed with its own key: only one that runs comes back");
    t_rule = 1; a = !strcmp(xrr_panel_hint(1), "TRACK MARK: hide") && !strcmp(xrr_panel_hint(0), "TRACK MARK: show"); t_rule = 0;
    CHECK(a && !strcmp(xrr_panel_hint(1), "SHIFT + TRACK MARK: hide") && !strcmp(xrr_panel_hint(0), "SHIFT + TRACK MARK: show"), "M7 the words for it, also with the stock keys"); t_rule = 1;

    /* the key itself: panels.c listens, and CDJ View and a panel may ask about the same press */
    const unsigned T = RRP_KEY_TRACKMARK, SH = RRP_KEY_SHIFT;
    away(); G = 1; xrr_panel_any(); a = press(T, 0, 1); int one = G == 0 && hidden == 1; b = xrr_panel_mark() && xrr_panel_mark() && G == 0 && hidden == 1 && !showed;
    CHECK(t_key && a == 1 && one && b, "K1 one press hides it, however many ask about that press");
    CHECK(press(T, 0, 1) == 1 && press(T, 0, 1) == 1 && press(T, 0, 1) == 1 && G == 1 && showed == 2 && hidden == 2, "K2 three presses in the same millisecond are three");
    away(); a = press(T, 0, 1); CHECK(a == 0 && !xrr_panel_mark() && !showed, "K3 no panel runs: not kept, CDJ View's line or the player has it");
    G = 1; press(SH, 1, 0); a = press(T, 0, 1); CHECK(a == 0 && G == 1, "K4 SHIFT + TRACK MARK: the player's"); t_rule = 0; a = press(T, 0, 1); CHECK(a == 1 && G == 0, "K5 with the stock keys that one is ours");
    t_key(SH, 1, RRP_OP_UP, NULL); a = press(T, 0, 1); CHECK(a == 0 && G == 0, "K6 and alone it is the player's"); t_rule = 1;
    t_records = 1; G = 1; xrr_panel_any(); a = press(T, 0, 1) == 1 && G == 0 && !strcmp(xrr_panel_hint(0), "TRACK MARK: show"); press(SH, 2, 0); b = press(T, 0, 1) == 0 && G == 0; t_key(SH, 2, RRP_OP_UP, NULL);
    CHECK(a && b && xrr_mark_alone(), "K7 while recording, TRACK MARK hides the panel and SHIFT + TRACK MARK reaches the player"); t_records = -1; CHECK(xrr_mark_alone(), "K8 nobody can tell: as if it did not"); t_records = 0;
    G = 1; t_open = 1; CHECK(press(T, 0, 1) == 0 && G == 1, "K9 the menu is open: not the panels'"); t_open = 0;
    /* VJ View's decks: part of the view, no panel */
    V = -1; CHECK(!xrr_panel_under(&P_V) && !xrr_panel_under(&P_V) && xrr_panel_under(&P_A) == -1 && g_n == 3, "U1 one thing of a view, and it is no panel");
    away(); a = press(T, 0, 1); CHECK(a == 0 && !showed && !hidden, "U2 another view: CDJ View's line has the key");
    V = 1; a = press(T, 0, 1) == 1 && V == 0; b = press(T, 0, 1) == 1 && V == 1; CHECK(a && b && xrr_panel_mark() && V == 1, "U3 TRACK MARK: the picture alone, and the decks again");
    G = 1; xrr_panel_any(); a = press(T, 0, 1) == 1 && G == 0 && V == 1; b = press(T, 0, 1) == 1 && G == 1 && V == 1; CHECK(a && b, "U4 a panel runs: it goes and comes back, the decks stay");
    G = -1; a = press(T, 0, 1) == 1 && V == 0; CHECK(a, "U5 it is off: the decks' turn again");
    V = 1; decks(0, 256, 1, 256); a = xrr_panel_side() == 0; decks(1, 256, 0, 256); CHECK(a && xrr_panel_side() == 1 && xrr_panel_any() == -1, "U6 they do not hold the side, and count as no panel");
    key(L, 0, 1); CHECK(A == 1 && V == 1, "U7 SHIFT + CUE/LOOP CALL < opens the FX page over them"); t_open = 1; CHECK(press(T, 0, 1) == 0 && V == 1 && A == 1, "U8 the menu or the list is open: the key is not theirs"); t_open = 0;
    A = -1; press(SH, 1, 0); CHECK(press(T, 0, 1) == 0 && V == 1, "U9 SHIFT + TRACK MARK: stock"); t_key(SH, 1, RRP_OP_UP, NULL); V = -1;

    away(); decks(1, 256, 1, 256); CHECK(key(L, 0, 1) && A == 1 && xrr_panel_side() == 0, "C1 CALL < on deck 1: the FX page, at its side");
    CHECK(key(L, 0, 1) && A == 0 && hidden == 1, "C2 the same key again: hidden");
    CHECK(key(L, 1, 1) && A == 1 && xrr_panel_side() == 1, "C3 on deck 2: at that side");
    CHECK(key(R, 1, 1) && G == 1 && A == 0, "C4 CALL >: the Groovebox in its place");
    D[1].loop = 1; showed = hidden = 0; CHECK(!key(L, 1, 0) && !key(R, 1, 0) && !showed && key(L, 1, 1) && showed == 1, "C5 in a loop: alone they are 1/2X and 2X, with SHIFT ours all the same"); D[1].loop = 0;
    away(); showed = 0; CHECK(!key(L, 0, 0) && !key(R, 1, 0) && !showed, "C6 without SHIFT: the stock call");
    D[0].unread = 1; CHECK(key(L, 0, 1) && !key(L, 0, 0), "C7 nobody can say whether it loops: that makes no difference"); D[0].unread = 0;
    t_groove = "off"; callkeys_follow(); a = !key(R, 0, 1) && key(L, 0, 1); t_groove = NULL; callkeys_follow(); a &= !key(R, 0, 1); t_groove = "demo"; callkeys_follow(); CHECK(a && key(R, 0, 1), "C8 the Groovebox is off in the menu: its key is stock");
    t_fx = "off"; callkeys_follow(); a = !key(L, 0, 1); t_fx = "on"; t_call = "stock"; callkeys_follow(); CHECK(a && !key(L, 0, 1) && !key(R, 0, 1), "C9 the FX page off, or call_keys = stock: stock"); t_call = "extendrr"; callkeys_follow();
    t_mods = 0; a = !key(L, 0, 1); t_mods = 1; t_computer = 1; CHECK(a && !key(L, 0, 1), "C10 all mods off, or a computer has the player: stock"); t_computer = 0;
    away(); a = callkeys_key(L, 1, RRP_OP_DOWN, 1); D[0].loop = 1; CHECK(a && callkeys_key(L, 1, RRP_OP_HOLD, 1) && callkeys_key(L, 1, RRP_OP_UP, 1) && !callkeys_key(L, 1, RRP_OP_UP, 1), "C11 whose a press is stays until it is let go"); D[0].loop = 0;
    CHECK(!callkeys_key(L, 0, RRP_OP_DOWN, 1) && !callkeys_key(L, 3, RRP_OP_DOWN, 1) && !callkeys_key(RRP_KEY_PLAY, 1, RRP_OP_DOWN, 1), "C12 no other key, and no other deck");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
