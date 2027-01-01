/* host_shiftfour_test.c -- SHIFT + TURN, the box with the screens: VJ View beside a fourth deck. It stays in the box, dim, and the line says why;
 * with up to three decks nothing is said, and nothing is chosen that the DJ did not choose.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static char g_said[8][80]; static unsigned g_ink[8]; static int g_saids;
#include "../src/core/xrr.h"
#include "../src/ui/ui.h"
static void note_text(const ui_surface *s, int x, int y, const ui_font *f, const char *t, unsigned fg, unsigned bg)
{
    if (g_saids < 8) { snprintf(g_said[g_saids], sizeof g_said[0], "%s", t); g_ink[g_saids++] = fg; }
    if (x < 0 || x + ui_text_w(f, t) > s->w) snprintf(g_said[7], sizeof g_said[7], "TOO WIDE: %s", t);
    (void)y; (void)bg;
}
#define ui_text(s, x, y, f, t, fg, bg) note_text(s, x, y, f, t, (unsigned)(fg), (unsigned)(bg))
#include "../src/mods/menu/shift.c"
#undef ui_text

const btn btn_all[1]; const int btn_n = 0;
const char *btn_what(const btn *b) { (void)b; return ""; }
int btn_other(const btn *b) { (void)b; return 0; }
void both_watch(unsigned id, unsigned ch, unsigned op) { (void)id; (void)ch; (void)op; }
void splash_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b) { (void)id; (void)ch; (void)op; (void)b; }
static int t_view, t_four, t_applied = -1; static const char *t_why;
const char *xrr_cdjview_why(int k) { return k == 2 ? t_why : NULL; }
int xrr_deck4_on(void) { return t_four; }
int xrr_mods_on(void) { return 1; }
int xrr_arcade_on(void) { return 0; }
static setting t_row = { .label = "Main screen", .key = "view" };
int set_count(void) { return 1; }
const setting *set_at(int i) { (void)i; return &t_row; }
int set_choices(int i) { (void)i; return 3; }
int set_now(int i) { (void)i; return t_view; }
int set_usable(int i) { (void)i; return 1; }
int set_apply(int i, int k) { (void)i; t_applied = k; return 0; }
void set_forget(void) { }
void set_text(int i, int k, char *o, size_t n) { static const char *const N[] = { "STOCK", "CDJ VIEW", "VJ VIEW" }; (void)i; snprintf(o, n, "%s", N[k < 0 ? t_view : k]); }

static int checks, failures;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)
static uint16_t px[800 * 200];
static void box(int at)
{
    memset(g_said, 0, sizeof g_said); g_saids = 0; screens(); g_at = at; g_show = SHIFT_SCREENS;
    const rrp_view *v = shift_view(SHIFT_SCREENS, px); if (v->w * v->h <= 800 * 200) v->render();
}
static int ink_of(const char *t) { for (int i = 0; i < g_saids; i++) if (!strcmp(g_said[i], t)) return (int)g_ink[i]; return -1; }

int main(void)
{
    box(0); CHECK(g_nscr == 3 && !g_four && ink_of("VJ VIEW") == (int)UI_WHITE && ink_of("Hold SHIFT and turn. PUSH or let go: open it") >= 0 && !g_said[7][0], "up to 3 decks: VJ VIEW is a screen like the others, and the line fits %s", g_said[7]);
    t_why = "NOT WITH 4 DECKS"; t_four = 1;
    box(1); CHECK(g_nscr == 3 && g_four == 2 && ink_of("VJ VIEW") == (int)UI_DIM && ink_of("CDJ VIEW") >= 0, "a fourth deck: VJ VIEW stays in the box, dim");
    CHECK(ink_of("Hold SHIFT and turn. PUSH or let go: open it") >= 0, "on CDJ VIEW the line is as ever");
    box(2); CHECK(ink_of("Not enough power for 4 decks and VJ View") >= 0 && !g_said[7][0], "on VJ VIEW the line says why, and it fits: %s", g_said[7]);
    CHECK(t_applied < 0, "the box alone changes nothing");
    t_why = "NOT HERE"; box(0); CHECK(g_nscr == 2 && !g_four, "a view that is not there for another reason is left out, as before");
    t_why = NULL; t_four = 0; box(0); CHECK(g_nscr == 3 && !g_four && ink_of("VJ VIEW") == (int)UI_WHITE, "the fourth deck is off again: as at the start");
    printf("RESULT %s (%d checks, %d failures)\n", failures ? "FAIL" : "ALL_PASS", checks, failures);
    return failures != 0;
}
