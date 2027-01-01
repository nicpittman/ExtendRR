/* demo.c -- ExtendRR: demo mode, the screen as in a shop window: everything there is, one after the other.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   demo = off (default) / start / when idle
 *   start       now, round and round until somebody ends it. A button more than a state: the setting is at once what it was before
 *   when idle   each time that for 2 minutes nobody has touched a key, no deck has played and the PLAY screen was up
 *
 * It only shows. No setting, no sound and no deck is changed: it is a picture lent to CDJ View's thread (cdjview.h), like RR
 * Arcade, drawn by the views' own renderers from a state of its own (demo_show.c). So there is nothing to put back when it
 * ends, however it ends. With a deck playing it shows that song; else two made-up ones that say so.
 *
 * Keys, only while its picture is on the screen: turn = the next one, push = go and use what is shown, BACK = end. Any other
 * button ends it and does what it always does, a touched jog wheel too; knobs and faders leave it alone. A message of the
 * player's, a list or another screen puts it away, as with every view.
 *
 * One block of about 1 MB while it runs and one canvas of at most 2.6 MB, none of it before or after. Log: DEMO lines.
 */
#include "../../core/xrr.h"
#include "../../platform/computer.h"
#include "../../platform/decks.h"
#include "../../platform/input.h"
#include "../../platform/stockui.h"
#include "../arcade/arcade_mod.h"
#include "../cdjview/cdjview.h"
#include "../../ask/tree.h"
#include "../../ask/menu.h"
#include "../../ask/visual_draw.h"
#include "demo_int.h"
#include "../../ask/busy.h"
#include "../beatx/beatx.h"

#define IDLE_MS 120000
#define COMES_MS 3000                     /* so long after it was asked for it may still come up */
#define COVERED_MS 60000

XRR_MAY_LACK(xrr_practice_on);
XRR_MAY_LACK(xrr_movie_on);          /* a film from the stick runs (src/mods/movies) */
XRR_MAY_LACK(xrr_fxpage_open);      /* fx_play.c, the key thread */
enum { OFF, START, IDLE };

static struct dm_show *g_d;                /* CDJ View's thread */
static volatile int g_lent, g_came, g_at, g_row = -1, g_turned;       /* lent out; it was on the screen; the scene, a card's row; turns not yet followed */
static volatile int g_asked;               /* START was chosen and it is not up yet: a key takes that back */
static volatile int g_use = -1;            /* PUSH: this scene's settings are to be switched on, by the poll thread */
static volatile long g_key;                /* the last key, or the last time something was going on */
static long g_idle_ms = IDLE_MS;

static const struct cdjv_guest GUEST;
int xrr_demo_shows(void) { return __atomic_load_n(&g_lent, __ATOMIC_ACQUIRE); }      /* for warn.c: its bottom line may be covered, its top not */
static void leave(const char *why) { if (__atomic_exchange_n(&g_lent, 0, __ATOMIC_ACQ_REL)) { xrr_cdjview_lend(NULL); xrr_log("DEMO ends: %s", why); } }

/* ---- on CDJ View's thread ---- */
static uint16_t *demo_open(void)
{
    if (!(g_d = malloc(sizeof *g_d))) { __atomic_store_n(&g_lent, 0, __ATOMIC_RELEASE); return NULL; }
    dm_show_start(g_d, xrr_now_ms());
    __atomic_store_n(&g_lent, 1, __ATOMIC_RELEASE); g_turned = 0;
    return g_d->out;
}
static void demo_close(void)
{
    if (__atomic_exchange_n(&g_lent, 0, __ATOMIC_ACQ_REL)) xrr_log("DEMO ends: SHIFT + BACK, or another screen");
    xrr_log("DEMO showed %u scenes", (unsigned)g_d->total);
    dm_show_end(g_d); free(g_d); g_d = NULL; g_row = -1;
}
static const char *demo_fell(void) { g_d = NULL; g_row = -1; __atomic_store_n(&g_lent, 0, __ATOMIC_RELEASE); return "THE DEMO"; }
static void demo_draw(const struct cdjv_state *s, long now)
{
    int by = __atomic_exchange_n(&g_turned, 0, __ATOMIC_ACQ_REL);
    for (int d = 0; d < 2; d++) if (s->deck[d].have & CDJV_MSG && s->deck[d].msg_bad && s->deck[d].msg[0]) { leave("the player has something to say"); return; }
    if (by) dm_show_go(g_d, by > 3 ? 3 : by < -3 ? -3 : by, now);
    if (dm_show_draw(g_d, s, now)) leave("no memory for its pictures");
    g_at = g_d->at; g_row = dm_show_row(g_d); g_came = 1;
}
static const struct cdjv_guest GUEST = { "demo", demo_open, demo_draw, demo_close, demo_fell };

/* ---- the key thread ---- */
static void use(void)                      /* PUSH: there, now */
{
    const struct dm_scene *c = &DM_SCENE[g_at]; int row = g_row;
    if (c->kind == DM_CDJ && !(c->how & DM_EARS)) { g_use = g_at; return; }
    if (c->kind == DM_VJ) { g_use = g_at; return; }
    leave("PUSH: to what it shows");
    if (c->kind == DM_FX && xrr_fxpage_open) xrr_fxpage_open();
    else if (c->kind == DM_GAME) xrr_arcade_open();
    else xrr_menu_open_at(c->kind == DM_CARD ? c->what : row >= 0 && tree_home(row) >= 0 ? tree_home(row) : PG_MAIN, row);      /* the page its row stands on, wherever that is */
}
static int demo_key(unsigned id, unsigned ch, unsigned op, const uint8_t *b)
{
    static volatile int shift[3], own[2];
    int turn = op == RRP_OP_TURN, shows = g_lent && xrr_cdjview_shows(&GUEST) && !xrr_page_open();
    if (op != RRP_OP_ANALOG && !(turn && id == RRP_KEY_JOG && !*(const int32_t *)(b + 12))) g_key = xrr_now_ms();
    if (id == RRP_KEY_SHIFT) { rrp_shift_track(shift, ch, op); return 0; }
    int sh = shift[1] || shift[2];
    if (id == RRP_KEY_KNOB && turn) {
        if (!shows || sh) return 0;
        __atomic_fetch_add(&g_turned, *(const int32_t *)(b + 12) > 0 ? 1 : -1, __ATOMIC_ACQ_REL);
        return 1;
    }
    if (id == RRP_KEY_KNOB || id == RRP_KEY_BACK) {
        int back = id == RRP_KEY_BACK, mine = op == RRP_OP_DOWN && shows && !sh;       /* SHIFT + BACK is CDJ View's, for everything that is lent */
        if (!rrp_press(&own[back], op, mine)) return 0;
        if (op == RRP_OP_DOWN) { if (back) leave("BACK"); else use(); }
        return 1;
    }
    if ((g_lent || g_asked) && op == RRP_OP_DOWN && !(sh && id == RRP_KEY_BROWSE)) { g_asked = 0; leave("a key of the player's"); }
    return 0;
}

/* ---- the setting, poll thread ---- */
static int setting(void)
{
    char v[16];
    if (!xrr_cfg("demo", v, sizeof v)) return OFF;
    return !strcmp(v, "start") ? START : !strcmp(v, "when idle") ? IDLE : OFF;
}
static int quiet(void)                     /* neither deck plays, as far as the player says. Not known: 0 */
{
    for (int d = 0; d < 2; d++) if (rrp_deck_plays(d)) return 0;
    return 1;
}
static int free_now(void) { return xrr_mods_on() && rrp_computer_mode() != 1 && !xrr_page_open() && !xrr_arcade_on() && !(xrr_movie_on && xrr_movie_on()) && !(xrr_practice_on && xrr_practice_on()) && !xrr_knob_taken() && rrp_stock_play_screen() == 1; }
static void put_on(int i)                  /* the view of scene i, as the menu would */
{
    static const char *const LAYOUT[] = { "double", "single", "stacked", "vertical" };
    const struct dm_scene *c = &DM_SCENE[i];
    xrr_log("DEMO PUSH: %s", c->name);
    if (c->kind == DM_CDJ) { xrr_cfg_set("cdjview_layout", LAYOUT[c->what & 3]); if (c->key) xrr_cfg_set(c->key, c->val); xrr_cfg_set("view", "cdj view"); }
    else { xrr_cfg_set("vj_picture", vis_scene_name(c->what)); xrr_cfg_set("view", "vj view"); }
}
static void demo_poll(void)
{
    static int was, used; static long seen; long now = xrr_now_ms(); int want = setting(), i;
    if (used) { used = 0; leave("PUSH: to what it shows"); }              /* the view is on by now: no look at the player's screen in between */
    if ((i = __atomic_exchange_n(&g_use, -1, __ATOMIC_ACQ_REL)) >= 0 && i < DM_SCENES && g_lent) { put_on(i); used = 1; }
    if (g_lent && (!xrr_mods_on() || rrp_computer_mode() == 1)) leave("all mods off, or a computer has the player");
    if (xrr_cdjview_shows(&GUEST)) seen = now; else if (g_lent && now - seen > (g_came ? COVERED_MS : COMES_MS)) leave(g_came ? "covered for a minute" : "it could not come up");
    if (want == START) { g_asked = 1; want = was; xrr_cfg_set("demo", was == IDLE ? "when idle" : "off"); }
    else if (want == OFF && was == IDLE) leave("off in the menu");
    was = want;
    if (g_lent) return;
    int by_hand = g_asked;
    if (want == IDLE && !by_hand && (!free_now() || !quiet())) g_key = now;      /* a song that has just ended is not nobody */
    if (by_hand ? xrr_page_open() || rrp_stock_play_screen() == 0 || !xrr_mods_on() : want != IDLE || now - g_key < g_idle_ms) return;      /* asked for: it waits for the PLAY screen */
    seen = now; g_came = 0; g_key = now;
    __atomic_store_n(&g_lent, 1, __ATOMIC_RELEASE);
    if (xrr_cdjview_lend(&GUEST)) { __atomic_store_n(&g_lent, 0, __ATOMIC_RELEASE); xrr_say("NO DEMO"); }
    else { xrr_log("DEMO starts: %s", by_hand ? "asked for" : "nobody was here for a while"); if (!__atomic_load_n(&g_lent, __ATOMIC_ACQUIRE)) xrr_cdjview_lend(NULL); }      /* a key came in between */
    g_asked = 0;
}
static int demo_init(void)
{
    char v[16];
    if (xrr_onkey_install() || xrr_onkey_claim(demo_key)) { xrr_log("DEMO_REFUSED it could not hear the keys, so nobody could end it"); return -1; }
    if (xrr_cfg("demo_idle_ms", v, sizeof v)) { long m = 0; for (const char *c = v; *c >= '0' && *c <= '9' && m < 10000000; c++) m = m * 10 + (*c - '0'); if (m >= 500) g_idle_ms = m; }      /* the tests' */
    g_key = xrr_now_ms();
    return 0;
}
const xrr_module xrr_mod_demo = { "demo", 0, demo_init, demo_poll, 1 };
