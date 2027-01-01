/* panels.c -- ExtendRR platform: our small windows over a view behave alike (panel.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include <string.h>
#include "../core/xrr.h"
#include "decks.h"
#include "input.h"
#include "panel.h"
#include "stockui.h"
#include "../ask/keys.h"
#include "../ask/menu.h"

XRR_MAY_LACK(xrr_screen_keys);         /* mods/menu/keyrule.h */
XRR_MAY_LACK(xrr_page_open);
XRR_MAY_LACK(xrr_cdjview_lent);        /* a game or the demo has the screen */

#define MOST 6
#define SAME_FADER 8                             /* of 256: two faders that are level */
static const struct xrr_panel *g_panel[MOST];
static const struct xrr_panel *g_under;          /* part of a view: VJ View's decks */
#define P_GET(x) __atomic_load_n(&(x), __ATOMIC_RELAXED)            /* the menu's thread and the key thread both look */
#define P_SET(x, v) __atomic_store_n(&(x), v, __ATOMIC_RELAXED)
static int g_opened[MOST], g_hidden[MOST];      /* a number that grows: which came last. 0 = not on the screen, never hidden */
static volatile int g_n, g_count, g_from = -1, g_side = -1;      /* g_side: held while one is up */

static int mark_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[4], own; (void)b;
    if (id == RRP_KEY_SHIFT) rrp_shift_track(shift, ch, op);
    if (id != RRP_KEY_TRACKMARK) return 0;
    return rrp_press(&own, op, op == RRP_OP_DOWN && xrr_mark_alone() == !(shift[1] || shift[2]) && !(xrr_page_open && xrr_page_open()) &&
                               !(xrr_cdjview_lent && xrr_cdjview_lent()) && xrr_panel_mark());
}
static void listen(void) { if (xrr_onkey_install() || xrr_onkey_claim(mark_key)) xrr_log("PANEL no place to see TRACK MARK: only CDJ View has it"); }
int xrr_panel_add(const struct xrr_panel *p)
{
    int n = __atomic_load_n(&g_n, __ATOMIC_ACQUIRE);
    if (!p || !p->name || !p->up || !p->hide || !p->show) return -1;
    for (int i = 0; i < n; i++) if (g_panel[i] == p) return 0;
    if (n >= MOST) { xrr_log("PANEL no place for %s", p->name); return -1; }
    g_panel[n] = p; __atomic_store_n(&g_n, n + 1, __ATOMIC_RELEASE);
    listen();
    return 0;
}
int xrr_panel_under(const struct xrr_panel *p)
{
    if (!p || !p->name || !p->up || !p->hide || !p->show || (g_under && g_under != p)) return -1;
    if (!g_under) { __atomic_store_n(&g_under, p, __ATOMIC_RELEASE); listen(); }
    return 0;
}
/* A panel also opens and closes with keys of its own: every question here looks what is up, and which of them is new */
static int look(int *top)
{
    int n = __atomic_load_n(&g_n, __ATOMIC_ACQUIRE), any = -1;
    if (top) *top = -1;
    for (int i = 0; i < n; i++) {
        int u = g_panel[i]->up();
        if (u == 1 && !P_GET(g_opened[i])) P_SET(g_opened[i], __atomic_add_fetch(&g_count, 1, __ATOMIC_RELAXED));
        else if (u != 1 && P_GET(g_opened[i])) { P_SET(g_opened[i], 0); if (!u) P_SET(g_hidden[i], __atomic_add_fetch(&g_count, 1, __ATOMIC_RELAXED)); }
        if (u > any) any = u > 0 ? 1 : u;
        if (top && u == 1 && (*top < 0 || P_GET(g_opened[i]) > P_GET(g_opened[*top]))) *top = i;
    }
    return any;
}
int xrr_panel_any(void) { return look(NULL); }
void xrr_panel_from(int deck)
{
    __atomic_store_n(&g_from, deck == 0 || deck == 1 ? deck : -1, __ATOMIC_RELAXED);
    __atomic_store_n(&g_side, -1, __ATOMIC_RELEASE);
}
static int side_now(void)
{
    int plays[2], fader[2], from = __atomic_load_n(&g_from, __ATOMIC_RELAXED);
    for (int d = 0; d < 2; d++) {
        struct rrp_transport t; struct rrp_mix m; uint32_t seen;
        plays[d] = !rrp_deck_transport(d, &t, &seen) && t.playing;
        fader[d] = rrp_deck_mix(d, &m) ? 0 : m.level;
    }
    if (plays[0] != plays[1]) return plays[0];
    if (from >= 0) return from;
    return fader[0] + SAME_FADER < fader[1] ? 0 : 1;      /* level: below, where the menu's lines are too */
}
int xrr_panel_side(void)
{
    int up = look(NULL) == 1, s = __atomic_load_n(&g_side, __ATOMIC_ACQUIRE);
    if (s >= 0 && up) return s;
    s = side_now(); __atomic_store_n(&g_side, s, __ATOMIC_RELEASE);
    return s;
}
static int mark_under(void)
{
    const struct xrr_panel *p = __atomic_load_n(&g_under, __ATOMIC_ACQUIRE);
    int u = p ? p->up() : -1;
    if (u < 0) return 0;
    if (u) p->hide(); else p->show();
    xrr_log("PANEL TRACK MARK: %s", p->name);
    return 1;
}
static int mark(void)
{
    int n = __atomic_load_n(&g_n, __ATOMIC_ACQUIRE), top, last = -1;
    if (look(&top) < 0) return mark_under();
    if (top >= 0) { g_panel[top]->hide(); xrr_log("PANEL %s hidden with TRACK MARK, it goes on", g_panel[top]->name); return 1; }
    for (int i = 0; i < n; i++) if (!g_panel[i]->up() && (last < 0 || P_GET(g_hidden[i]) > P_GET(g_hidden[last]))) last = i;
    if (last < 0) return mark_under();
    xrr_panel_from(-1); g_panel[last]->show(); look(NULL); xrr_log("PANEL %s there again with TRACK MARK", g_panel[last]->name);
    return 1;
}
int xrr_panel_mark(void)
{
    static unsigned seen; static int was;            /* the last press that was asked about, and the answer */
    unsigned n = xrr_key_count();
    if (n != seen) { seen = n; was = mark(); }
    return was;
}
int xrr_mark_alone(void) { return (xrr_screen_keys ? xrr_screen_keys() : xrr_mods_on()); }
void xrr_panel_alone(const struct xrr_panel *p, int deck)
{
    int n = __atomic_load_n(&g_n, __ATOMIC_ACQUIRE);
    for (int i = 0; i < n; i++) if (g_panel[i] != p && g_panel[i]->up() == 1) g_panel[i]->hide();
    look(NULL); xrr_panel_from(deck);
}
int xrr_panel_call(const char *name, int deck)
{
    int n = __atomic_load_n(&g_n, __ATOMIC_ACQUIRE), at = -1;
    for (int i = 0; i < n; i++) if (!strcmp(g_panel[i]->name, name)) at = i;
    if (at < 0) return 0;
    if (g_panel[at]->up() == 1) { g_panel[at]->hide(); xrr_log("PANEL %s hidden with CUE/LOOP CALL", name); return 1; }
    xrr_panel_alone(g_panel[at], deck);                        /* they share the place */
    g_panel[at]->show(); look(NULL); xrr_log("PANEL %s with CUE/LOOP CALL, deck %d", name, deck + 1);
    return 1;
}
const char *xrr_panel_hint(int up)
{
    int alone = xrr_mark_alone();
    return up ? alone ? "TRACK MARK: hide" : "SHIFT + TRACK MARK: hide" : alone ? "TRACK MARK: show" : "SHIFT + TRACK MARK: show";
}
